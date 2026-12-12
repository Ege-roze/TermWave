#pragma once
#include "miniaudio.h"
namespace tw {
ma_decoding_backend_vtable* m4a_backend();
bool m4a_available();
}
