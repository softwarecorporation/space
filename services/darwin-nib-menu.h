#ifndef SPACE_DARWIN_NIB_MENU_H
#define SPACE_DARWIN_NIB_MENU_H

/* Detached command projection, not an unarchive/launch result. Identities and
 * source_index refer to this archive, not to a new menu's insertion order. */
struct darwin_menu_command {
    unsigned owner, delegate, menu, item, target, source_index, source_count;
    char menu_title[256], item_title[256], key[32], action[256];
};

int darwin_nib_menu_command(const unsigned char *bytes, unsigned size, const char *outlet,
                            const char *action, struct darwin_menu_command *out);
#endif
