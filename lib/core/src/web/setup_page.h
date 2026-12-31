#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// The web page of the setup, packed with gzip. See scripts/generate_web_page.py.
extern const char* const setup_page;
extern const size_t setup_page_size;

#ifdef __cplusplus
}
#endif
