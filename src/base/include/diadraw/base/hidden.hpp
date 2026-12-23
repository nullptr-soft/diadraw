#pragma once

// DD_HIDDEN marks what is private to libdiadraw but shared between its sources (a private header's
// classes and functions): hidden, so that a -fPIC build (the Python and Node bindings) can call
// and inline them directly rather than through the PLT, and does not export them. PE/COFF has no
// symbol visibility, and MinGW's GCC warns about the attribute.

#if defined(__GNUC__) && !defined(_WIN32)
#define DD_HIDDEN [[gnu::visibility("hidden")]]
#else
#define DD_HIDDEN
#endif
