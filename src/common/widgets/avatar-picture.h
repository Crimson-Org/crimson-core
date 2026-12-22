#pragma once

#include <adwaita.h>

/* Shows the picture in the avatar, smooth also when it is smaller than the avatar, or the initials for NULL */
void show_avatar_picture(AdwAvatar *avatar, GdkPaintable *paintable);
