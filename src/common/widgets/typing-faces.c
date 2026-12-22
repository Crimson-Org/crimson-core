#include "common/widgets/typing-faces.h"

/* How many avatars show, how far each lies over the one before, and how much of them rises into view */
#define MOST_FACES 3
#define OVERLAP 12
#define SHOWN_PART 0.5
/* Room around the avatars for their hop, squash and shadow, since they are clipped to the widget */
#define HOP_ROOM 16
#define SIDE_ROOM 4
#define RISE_MILLISECONDS 340
#define ID_KEY "person-id"

struct _CrimsonTypingFaces {
	GtkWidget parent_instance;
	int size;
	FaceFiller fill;
	gpointer data;
	AdwAnimation *animation;
	/* How far the avatars are up, from 0 below the edge to 1, and a little past it as they bob */
	double rise;
	gboolean is_up;
};

G_DEFINE_FINAL_TYPE(CrimsonTypingFaces, crimson_typing_faces, GTK_TYPE_WIDGET)


static void remove_faces(GtkWidget *first) {
	while (first) {
		GtkWidget *next = gtk_widget_get_next_sibling(first);
		gtk_widget_unparent(first);
		first = next;
	}
}


static void set_rise(double rise, gpointer data) {
	CrimsonTypingFaces *faces = data;
	faces->rise = rise;
	gtk_widget_queue_allocate(GTK_WIDGET(faces));
}


/* Sunk avatars are taken away, since their endless hop would otherwise restyle and redraw the window every frame */
static void finish_rise(AdwAnimation *animation, CrimsonTypingFaces *faces) {
	if (!faces->is_up)
		remove_faces(gtk_widget_get_first_child(GTK_WIDGET(faces)));
}


static void measure_faces(GtkWidget *widget, GtkOrientation orientation, int for_size, int *minimum, int *natural,
	int *minimum_baseline, int *natural_baseline) {
	CrimsonTypingFaces *faces = CRIMSON_TYPING_FACES(widget);
	int count = 0;
	for (GtkWidget *face = gtk_widget_get_first_child(widget); face; face = gtk_widget_get_next_sibling(face)) {
		/* GTK warns when a child is placed without being measured */
		gtk_widget_measure(face, orientation, -1, NULL, NULL, NULL, NULL);
		count++;
	}
	if (orientation == GTK_ORIENTATION_VERTICAL)
		*minimum = HOP_ROOM + (int)(faces->size * SHOWN_PART);
	else
		*minimum = count ? 2 * SIDE_ROOM + faces->size + (count - 1) * (faces->size - OVERLAP) : 0;
	*natural = *minimum;
}


static void place_faces(GtkWidget *widget, int width, int height, int baseline) {
	CrimsonTypingFaces *faces = CRIMSON_TYPING_FACES(widget);
	GtkAllocation place = {SIDE_ROOM, HOP_ROOM + (int)(height * (1 - faces->rise)), faces->size, faces->size};
	for (GtkWidget *face = gtk_widget_get_first_child(widget); face; face = gtk_widget_get_next_sibling(face)) {
		gtk_widget_size_allocate(face, &place, -1);
		place.x += faces->size - OVERLAP;
	}
}


/* The messages beside and above the avatars keep their clicks */
static gboolean contains_nothing(GtkWidget *widget, double x, double y) {
	return FALSE;
}


static void dispose_faces(GObject *object) {
	CrimsonTypingFaces *faces = CRIMSON_TYPING_FACES(object);
	g_clear_object(&faces->animation);
	remove_faces(gtk_widget_get_first_child(GTK_WIDGET(faces)));
	G_OBJECT_CLASS(crimson_typing_faces_parent_class)->dispose(object);
}


static void crimson_typing_faces_class_init(CrimsonTypingFacesClass *class) {
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(class);
	G_OBJECT_CLASS(class)->dispose = dispose_faces;
	widget_class->measure = measure_faces;
	widget_class->size_allocate = place_faces;
	widget_class->contains = contains_nothing;
}


static void crimson_typing_faces_init(CrimsonTypingFaces *faces) {
	GtkWidget *widget = GTK_WIDGET(faces);
	gtk_widget_set_overflow(widget, GTK_OVERFLOW_HIDDEN);
	gtk_widget_set_halign(widget, GTK_ALIGN_START);
	gtk_widget_set_valign(widget, GTK_ALIGN_END);
	faces->animation = adw_timed_animation_new(widget, 0, 1, RISE_MILLISECONDS,
		adw_callback_animation_target_new(set_rise, faces, NULL));
	g_signal_connect(faces->animation, "done", G_CALLBACK(finish_rise), faces);
}


GtkWidget *crimson_typing_faces_new(int size, FaceFiller fill, gpointer data) {
	CrimsonTypingFaces *faces = g_object_new(CRIMSON_TYPE_TYPING_FACES, NULL);
	faces->size = size;
	faces->fill = fill;
	faces->data = data;
	return GTK_WIDGET(faces);
}


static void add_face(CrimsonTypingFaces *faces, const char *id) {
	GtkWidget *face = adw_avatar_new(faces->size, NULL, TRUE);
	g_object_set_data_full(G_OBJECT(face), ID_KEY, g_strdup(id), g_free);
	gtk_widget_add_css_class(face, "typing-face");
	faces->fill(ADW_AVATAR(face), id, faces->data);
	gtk_widget_set_parent(face, GTK_WIDGET(faces));
}


/* The first avatars that stay the same are kept, since a new one starts its hop over */
static void replace_faces(CrimsonTypingFaces *faces, const char *const *ids) {
	g_autoptr(GPtrArray) sorted = g_ptr_array_new();
	for (; *ids; ids++)
		g_ptr_array_add(sorted, (gpointer)*ids);
	g_ptr_array_sort_values(sorted, (GCompareFunc)g_strcmp0);
	guint count = MIN(sorted->len, MOST_FACES), kept = 0;
	GtkWidget *face = gtk_widget_get_first_child(GTK_WIDGET(faces));
	while (face && kept < count
		&& g_strcmp0(g_object_get_data(G_OBJECT(face), ID_KEY), g_ptr_array_index(sorted, kept)) == 0) {
		face = gtk_widget_get_next_sibling(face);
		kept++;
	}
	remove_faces(face);
	for (; kept < count; kept++)
		add_face(faces, g_ptr_array_index(sorted, kept));
}


void crimson_typing_faces_show(CrimsonTypingFaces *faces, const char *const *ids) {
	gboolean is_up = ids && *ids;
	if (is_up)
		replace_faces(faces, ids);
	if (is_up == faces->is_up)
		return;
	faces->is_up = is_up;
	/* Resetting moves the avatars back to where the last bob started, so where they are now is read first */
	double rise = faces->rise;
	AdwTimedAnimation *animation = ADW_TIMED_ANIMATION(faces->animation);
	adw_animation_reset(faces->animation);
	adw_timed_animation_set_value_from(animation, rise);
	adw_timed_animation_set_value_to(animation, is_up ? 1 : 0);
	adw_timed_animation_set_easing(animation, is_up ? ADW_EASE_OUT_BACK : ADW_EASE_IN_CUBIC);
	adw_animation_play(faces->animation);
}


void crimson_typing_faces_clear(CrimsonTypingFaces *faces) {
	adw_animation_reset(faces->animation);
	faces->is_up = FALSE;
	remove_faces(gtk_widget_get_first_child(GTK_WIDGET(faces)));
	set_rise(0, faces);
}
