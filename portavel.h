/* Pequenas macros para arquivos grandes (>2 GB) em macOS, Linux e Windows. */
#ifndef PORTAVEL_H
#define PORTAVEL_H

#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif

#include <stdint.h>
#include <stdio.h>

#ifdef _WIN32
#define FSEEK64(f, o, w) _fseeki64((f), (__int64)(o), (w))
#define FTELL64(f) ((int64_t)_ftelli64(f))
#else
#define FSEEK64(f, o, w) fseeko((f), (off_t)(o), (w))
#define FTELL64(f) ((int64_t)ftello(f))
#endif

#endif
