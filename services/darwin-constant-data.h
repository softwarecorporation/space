#pragma once
#include <stdint.h>

/* Guest ABI for immutable, provider-image-backed NSData. No allocator or
 * destructor: the selected provider is mapped read-only until process exit. */
struct constant_data { const void *isa; const uint8_t *bytes; long length; };
