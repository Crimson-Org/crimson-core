#pragma once

#include <adwaita.h>

/* The avatars of who is typing, which rise halfway over the bottom edge of a chat and hop there until they stop.
 * It is the overlay of a chat, at its bottom, and only the avatars themselves take the pointer */
#define CRIMSON_TYPE_TYPING_FACES (crimson_typing_faces_get_type())
G_DECLARE_FINAL_TYPE(CrimsonTypingFaces, crimson_typing_faces, CRIMSON, TYPING_FACES, GtkWidget)

/* Gives a new avatar the name, picture and tooltip of the person with this ID */
typedef void (*FaceFiller)(AdwAvatar *face, const char *id, gpointer data);

GtkWidget *crimson_typing_faces_new(int size, FaceFiller fill, gpointer data);
/* Shows these people, or sinks the avatars for NULL or an empty list */
void crimson_typing_faces_show(CrimsonTypingFaces *faces, const char *const *ids);
/* Takes the avatars away at once, as when another chat opens */
void crimson_typing_faces_clear(CrimsonTypingFaces *faces);
