#pragma once

/* PCH1: the selected CF store reports committed changes in its current
 * application domain. One activation-local listener; NULL disconnects it. */
typedef void preference_changed(const void *key);
typedef void preference_listen(preference_changed *listener);
