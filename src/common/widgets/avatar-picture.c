#include "common/widgets/avatar-picture.h"

/* The middle of a picture, as large a square as fits. An avatar goes on listening to a moving picture after the avatar
 * itself is gone, unless the picture is square, and it draws a small one rough */
#define CRIMSON_TYPE_SQUARE_PICTURE (crimson_square_picture_get_type())
G_DECLARE_FINAL_TYPE(CrimsonSquarePicture, crimson_square_picture, CRIMSON, SQUARE_PICTURE, GObject)

struct _CrimsonSquarePicture {
	GObject parent_instance;
	GdkPaintable *whole;
};

static void implement_paintable(GdkPaintableInterface *paintable);

G_DEFINE_FINAL_TYPE_WITH_CODE(CrimsonSquarePicture, crimson_square_picture, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE, implement_paintable))


static void crimson_square_picture_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot, double width, double height) {
	GdkPaintable *whole = CRIMSON_SQUARE_PICTURE(paintable)->whole;
	double whole_width = gdk_paintable_get_intrinsic_width(whole), whole_height = gdk_paintable_get_intrinsic_height(whole);
	double scale = MAX(width / whole_width, height / whole_height);
	graphene_rect_t place;

	whole_width *= scale;
	whole_height *= scale;
	graphene_rect_init(&place, 0, 0, (float)whole_width, (float)whole_height);
	gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0, 0, (float)width, (float)height));
	gtk_snapshot_translate(snapshot,
		&GRAPHENE_POINT_INIT((float)(width - whole_width) / 2, (float)(height - whole_height) / 2));
	if (GDK_IS_TEXTURE(whole))
		gtk_snapshot_append_scaled_texture(snapshot, GDK_TEXTURE(whole), GSK_SCALING_FILTER_TRILINEAR, &place);
	else
		gdk_paintable_snapshot(whole, snapshot, whole_width, whole_height);
	gtk_snapshot_pop(snapshot);
}


static int crimson_square_picture_get_side(GdkPaintable *paintable) {
	GdkPaintable *whole = CRIMSON_SQUARE_PICTURE(paintable)->whole;

	return MIN(gdk_paintable_get_intrinsic_width(whole), gdk_paintable_get_intrinsic_height(whole));
}


static GdkPaintableFlags crimson_square_picture_get_flags(GdkPaintable *paintable) {
	return gdk_paintable_get_flags(CRIMSON_SQUARE_PICTURE(paintable)->whole);
}


static void implement_paintable(GdkPaintableInterface *paintable) {
	paintable->snapshot = crimson_square_picture_snapshot;
	paintable->get_intrinsic_width = crimson_square_picture_get_side;
	paintable->get_intrinsic_height = crimson_square_picture_get_side;
	paintable->get_flags = crimson_square_picture_get_flags;
}


static void crimson_square_picture_finalize(GObject *object) {
	g_clear_object(&CRIMSON_SQUARE_PICTURE(object)->whole);
	G_OBJECT_CLASS(crimson_square_picture_parent_class)->finalize(object);
}


static void crimson_square_picture_class_init(CrimsonSquarePictureClass *class) {
	G_OBJECT_CLASS(class)->finalize = crimson_square_picture_finalize;
}


static void crimson_square_picture_init(CrimsonSquarePicture *picture) {
}


static GdkPaintable *crimson_square_picture_new(GdkPaintable *whole) {
	CrimsonSquarePicture *picture = g_object_new(CRIMSON_TYPE_SQUARE_PICTURE, NULL);

	picture->whole = g_object_ref(whole);
	g_signal_connect_object(whole, "invalidate-contents", G_CALLBACK(gdk_paintable_invalidate_contents), picture,
		G_CONNECT_SWAPPED);
	return GDK_PAINTABLE(picture);
}


void show_avatar_picture(AdwAvatar *avatar, GdkPaintable *paintable) {
	g_autoptr(GdkPaintable) square = paintable ? crimson_square_picture_new(paintable) : NULL;

	adw_avatar_set_custom_image(avatar, square);
}
