#include "common/widgets/avatar-picture.h"

/* A still picture that stays smooth when it is drawn larger than it is */
#define CRIMSON_TYPE_SMOOTH_PICTURE (crimson_smooth_picture_get_type())
G_DECLARE_FINAL_TYPE(CrimsonSmoothPicture, crimson_smooth_picture, CRIMSON, SMOOTH_PICTURE, GObject)

struct _CrimsonSmoothPicture {
	GObject parent_instance;
	GdkTexture *texture;
};

static void implement_paintable(GdkPaintableInterface *paintable);

G_DEFINE_FINAL_TYPE_WITH_CODE(CrimsonSmoothPicture, crimson_smooth_picture, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE, implement_paintable))


static void crimson_smooth_picture_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot, double width, double height) {
	gtk_snapshot_append_scaled_texture(GTK_SNAPSHOT(snapshot), CRIMSON_SMOOTH_PICTURE(paintable)->texture,
		GSK_SCALING_FILTER_LINEAR, &GRAPHENE_RECT_INIT(0, 0, (float)width, (float)height));
}


static int crimson_smooth_picture_get_intrinsic_width(GdkPaintable *paintable) {
	return gdk_texture_get_width(CRIMSON_SMOOTH_PICTURE(paintable)->texture);
}


static int crimson_smooth_picture_get_intrinsic_height(GdkPaintable *paintable) {
	return gdk_texture_get_height(CRIMSON_SMOOTH_PICTURE(paintable)->texture);
}


static GdkPaintableFlags crimson_smooth_picture_get_flags(GdkPaintable *paintable) {
	return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}


static void implement_paintable(GdkPaintableInterface *paintable) {
	paintable->snapshot = crimson_smooth_picture_snapshot;
	paintable->get_intrinsic_width = crimson_smooth_picture_get_intrinsic_width;
	paintable->get_intrinsic_height = crimson_smooth_picture_get_intrinsic_height;
	paintable->get_flags = crimson_smooth_picture_get_flags;
}


static void crimson_smooth_picture_finalize(GObject *object) {
	g_clear_object(&CRIMSON_SMOOTH_PICTURE(object)->texture);
	G_OBJECT_CLASS(crimson_smooth_picture_parent_class)->finalize(object);
}


static void crimson_smooth_picture_class_init(CrimsonSmoothPictureClass *class) {
	G_OBJECT_CLASS(class)->finalize = crimson_smooth_picture_finalize;
}


static void crimson_smooth_picture_init(CrimsonSmoothPicture *picture) {
}


static GdkPaintable *crimson_smooth_picture_new(GdkTexture *texture) {
	CrimsonSmoothPicture *picture = g_object_new(CRIMSON_TYPE_SMOOTH_PICTURE, NULL);

	picture->texture = g_object_ref(texture);
	return GDK_PAINTABLE(picture);
}


/* The avatar enlarges a small texture without smoothing it, but leaves any other paintable to draw itself */
void show_avatar_picture(AdwAvatar *avatar, GdkPaintable *paintable) {
	int size = adw_avatar_get_size(avatar) * gtk_widget_get_scale_factor(GTK_WIDGET(avatar));
	gboolean is_enlarged = GDK_IS_TEXTURE(paintable)
		&& MIN(gdk_paintable_get_intrinsic_width(paintable), gdk_paintable_get_intrinsic_height(paintable)) < size;
	g_autoptr(GdkPaintable) smooth = is_enlarged ? crimson_smooth_picture_new(GDK_TEXTURE(paintable)) : NULL;

	adw_avatar_set_custom_image(avatar, smooth ? smooth : paintable);
}
