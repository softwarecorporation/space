#pragma once

/* Private OWR1 ABI. REGISTER consumes no ownership and returns a subscription
 * (NULL only for a registered, immortal Class). A successful LOAD_RETAINED
 * must be balanced by releasing the object; LIVE never returns an object. */
enum observer_op { OBS_REGISTER, OBS_LOAD_RETAINED, OBS_FORGET, OBS_LIVE };
typedef void *observer_call(enum observer_op, const void *);
