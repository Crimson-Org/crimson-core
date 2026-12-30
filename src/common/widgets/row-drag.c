#include "common/widgets/row-drag.h"

typedef struct {
	GtkListBox *list;
	/* The row under the last press, the row being dragged, and the row that shows the line. Each may go away at any time */
	GtkWidget *pressed, *dragged, *marked;
	/* Where the pointer is over the scrolled window, which stays while the rows scroll under it */
	double pointer;
	guint scrolling;
	RowMoved moved;
	gpointer data;
} RowDrag;


static GtkWidget *get_scroller(RowDrag *drag) {
	return gtk_widget_get_ancestor(GTK_WIDGET(drag->list), GTK_TYPE_SCROLLED_WINDOW);
}


static double convert_height(GtkWidget *from, GtkWidget *to, double y) {
	graphene_point_t point;

	return gtk_widget_compute_point(from, to, &GRAPHENE_POINT_INIT(0, (float)y), &point) ? point.y : y;
}


/* The gap is named by the row below it, so the end of the list is the number of rows */
static guint find_gap(RowDrag *drag, double y) {
	GtkListBoxRow *row;
	guint gap = 0;
	graphene_rect_t bounds;

	while ((row = gtk_list_box_get_row_at_index(drag->list, (int)gap))
		&& gtk_widget_compute_bounds(GTK_WIDGET(row), GTK_WIDGET(drag->list), &bounds)
		&& y > bounds.origin.y + bounds.size.height / 2)
		gap++;
	return gap;
}


static void clear_mark(RowDrag *drag) {
	if (drag->marked) {
		gtk_widget_remove_css_class(drag->marked, "drop-before");
		gtk_widget_remove_css_class(drag->marked, "drop-after");
	}
	g_clear_weak_pointer(&drag->marked);
}


/* The gaps on either side of the dragged row would change nothing, so they show no line */
static void mark_gap(RowDrag *drag, double y) {
	guint gap = find_gap(drag, y);
	guint from = (guint)gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(drag->dragged));

	clear_mark(drag);
	if (gap == from || gap == from + 1)
		return;
	GtkListBoxRow *below = gtk_list_box_get_row_at_index(drag->list, (int)gap);
	GtkListBoxRow *marked = below ? below : gtk_list_box_get_row_at_index(drag->list, (int)gap - 1);
	g_set_weak_pointer(&drag->marked, GTK_WIDGET(marked));
	gtk_widget_add_css_class(drag->marked, below ? "drop-before" : "drop-after");
}


static void stop_scrolling(RowDrag *drag) {
	if (drag->scrolling)
		gtk_widget_remove_tick_callback(GTK_WIDGET(drag->list), drag->scrolling);
	drag->scrolling = 0;
}


/* Faster the closer the pointer is to the edge, as GTK's own list views scroll */
static gboolean scroll_near_edge(GtkWidget *list, GdkFrameClock *clock, gpointer data) {
	const double EDGE = 30, SLOWNESS = 3;
	RowDrag *drag = data;
	GtkWidget *scroller = get_scroller(drag);
	double below = gtk_widget_get_height(scroller) - drag->pointer;
	double step = drag->pointer < EDGE ? drag->pointer - EDGE : below < EDGE ? EDGE - below : 0;

	if (step == 0 || !drag->dragged)
		return G_SOURCE_CONTINUE;
	GtkAdjustment *scroll = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroller));
	gtk_adjustment_set_value(scroll, gtk_adjustment_get_value(scroll) + step / SLOWNESS);
	mark_gap(drag, convert_height(scroller, list, drag->pointer));
	return G_SOURCE_CONTINUE;
}


static void press_row(GtkGestureClick *click, int presses, double x, double y, RowDrag *drag) {
	g_set_weak_pointer(&drag->pressed, GTK_WIDGET(gtk_list_box_get_row_at_y(drag->list, (int)y)));
}


/* A press that ends on the row where it began picks it, as with a button. The list itself forgets a press that is held or
 * that slides a little */
static void release_row(GtkGestureClick *click, int presses, double x, double y, RowDrag *drag) {
	GtkListBoxRow *row = gtk_list_box_get_row_at_y(drag->list, (int)y);

	if (row && GTK_WIDGET(row) == drag->pressed)
		gtk_list_box_select_row(drag->list, row);
}


static GdkContentProvider *start_drag(GtkDragSource *source, double x, double y, RowDrag *drag) {
	GtkWidget *row = GTK_WIDGET(gtk_list_box_get_row_at_y(drag->list, (int)y));
	graphene_point_t grip;

	if (!row || !gtk_widget_compute_point(GTK_WIDGET(drag->list), row, &GRAPHENE_POINT_INIT((float)x, (float)y), &grip))
		return NULL;
	g_autoptr(GdkPaintable) picture = gtk_widget_paintable_new(row);
	/* The row may change or go away while it is dragged, so its picture stays as it was */
	g_autoptr(GdkPaintable) still = gdk_paintable_get_current_image(picture);
	gtk_drag_source_set_icon(source, still, (int)grip.x, (int)grip.y);
	g_set_weak_pointer(&drag->dragged, row);
	return gdk_content_provider_new_typed(GTK_TYPE_LIST_BOX_ROW, row);
}


static void leave_list(GtkDropTarget *target, RowDrag *drag) {
	stop_scrolling(drag);
	clear_mark(drag);
}


static void end_drag(GtkDragSource *source, GdkDrag *gdk_drag, gboolean is_deleting, RowDrag *drag) {
	leave_list(NULL, drag);
	g_clear_weak_pointer(&drag->dragged);
}


static GdkDragAction follow_drag(GtkDropTarget *target, double x, double y, RowDrag *drag) {
	GtkWidget *scroller = get_scroller(drag);

	/* A row of another list has no place in this one */
	if (!drag->dragged)
		return (GdkDragAction)0;
	mark_gap(drag, y);
	if (scroller) {
		drag->pointer = convert_height(GTK_WIDGET(drag->list), scroller, y);
		if (!drag->scrolling)
			drag->scrolling = gtk_widget_add_tick_callback(GTK_WIDGET(drag->list), scroll_near_edge, drag, NULL);
	}
	return GDK_ACTION_MOVE;
}


static gboolean drop_row(GtkDropTarget *target, const GValue *value, double x, double y, RowDrag *drag) {
	guint gap = find_gap(drag, y);

	leave_list(target, drag);
	if (!drag->dragged)
		return FALSE;
	guint from = (guint)gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(drag->dragged));
	/* Taking the row out moves every gap below it up by one */
	guint to = gap > from ? gap - 1 : gap;
	if (to == from) {
		release_row(NULL, 1, x, y, drag);
		return FALSE;
	}
	drag->moved(from, to, drag->data);
	return TRUE;
}


static void free_row_drag(gpointer data) {
	RowDrag *drag = data;

	g_clear_weak_pointer(&drag->pressed);
	g_clear_weak_pointer(&drag->dragged);
	g_clear_weak_pointer(&drag->marked);
	g_free(drag);
}


void allow_row_drag(GtkListBox *list, RowMoved moved, gpointer data) {
	RowDrag *drag = g_new0(RowDrag, 1);
	GtkGesture *click = gtk_gesture_click_new();
	GtkDragSource *source = gtk_drag_source_new();
	GtkDropTarget *target = gtk_drop_target_new(GTK_TYPE_LIST_BOX_ROW, GDK_ACTION_MOVE);

	drag->list = list;
	drag->moved = moved;
	drag->data = data;
	g_signal_connect(click, "pressed", G_CALLBACK(press_row), drag);
	g_signal_connect(click, "released", G_CALLBACK(release_row), drag);
	gtk_widget_add_controller(GTK_WIDGET(list), GTK_EVENT_CONTROLLER(click));
	gtk_drag_source_set_actions(source, GDK_ACTION_MOVE);
	g_signal_connect(source, "prepare", G_CALLBACK(start_drag), drag);
	g_signal_connect(source, "drag-end", G_CALLBACK(end_drag), drag);
	gtk_widget_add_controller(GTK_WIDGET(list), GTK_EVENT_CONTROLLER(source));
	g_signal_connect(target, "enter", G_CALLBACK(follow_drag), drag);
	g_signal_connect(target, "motion", G_CALLBACK(follow_drag), drag);
	g_signal_connect(target, "leave", G_CALLBACK(leave_list), drag);
	g_signal_connect(target, "drop", G_CALLBACK(drop_row), drag);
	gtk_widget_add_controller(GTK_WIDGET(list), GTK_EVENT_CONTROLLER(target));
	g_object_set_data_full(G_OBJECT(list), "row-drag", drag, free_row_drag);
}
