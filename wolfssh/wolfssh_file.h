/* wolfssh_file.h
 *
 * Copyright (C) 2014-2026 wolfSSL Inc.
 *
 * This file is part of wolfSSH.
 *
 * wolfSSH is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfSSH is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with wolfSSH.  If not, see <http://www.gnu.org/licenses/>.
 */


/*
 * The wolfssh_file module is the file I/O API used inside the library by
 * wolfSSH and wolfSFTP. A single type, WOLFSSH_FILE, hides the platform's
 * file representation; the functions are implemented by a per-platform
 * backend file, src/wolfssh_file_<backend>.c. The API is POSIX-shaped and
 * returns wolfSSH error codes -- callers should not look at errno. A
 * backend that has no analog for a function returns WS_UNIMPLEMENTED_E.
 *
 * This is an internal API. Applications outside the library should use
 * their platform's native file APIs.
 */


#ifdef WOLFSSL_USER_SETTINGS
    #include <wolfssl/wolfcrypt/settings.h>
#else
    #include <wolfssl/options.h>
#endif
#include <wolfssl/wolfcrypt/types.h>
#include <wolfssh/settings.h>
#include <wolfssh/visibility.h>

#ifndef WOLFSSH_WOLFSSH_FILE_H
#define WOLFSSH_WOLFSSH_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(NO_FILESYSTEM)

    /* User backend. There is no underlying filesystem; every function
     * in the backend returns WS_UNIMPLEMENTED_E. */
    typedef struct WOLFSSH_FILE {
        void* file;
        void* heap;
        void* ctx;
    } WOLFSSH_FILE;

    typedef struct WOLFSSH_DIR {
        void* dir;
        void* heap;
        void* ctx;
    } WOLFSSH_DIR;

    typedef struct WOLFSSH_FILE_STAT {
        word32 mode;
    } WOLFSSH_FILE_STAT;

    typedef struct WOLFSSH_FILE_MODE {
        word32 mode;
    } WOLFSSH_FILE_MODE;

    #define WOLFSSH_SEEK_SET 0
    #define WOLFSSH_SEEK_CUR 1
    #define WOLFSSH_SEEK_END 2

#elif defined(USE_WINDOWS_API)

    /* Win32 backend. The struct definitions arrive with
     * src/wolfssh_file_win32.c. */
    typedef struct WOLFSSH_FILE WOLFSSH_FILE;
    typedef struct WOLFSSH_DIR WOLFSSH_DIR;
    typedef struct WOLFSSH_FILE_STAT WOLFSSH_FILE_STAT;
    typedef struct WOLFSSH_FILE_MODE WOLFSSH_FILE_MODE;

#else

    /* POSIX backend. Wraps stdio streams and dirent directories. */
    #include <stdio.h>
    #include <dirent.h>
    #include <sys/stat.h>
    #include <sys/types.h>

    /* Allows wolfSSH to track a file without caring
     * about how it is handled. wolfSSH will treat this
     * as opaque. */
    typedef struct WOLFSSH_FILE {
        FILE* file;
        void* heap;
        void* ctx;
    } WOLFSSH_FILE;

    /* Allows wolfSSH to track a directory without caring
     * about how it is handled. wolfSSH will treat this
     * as opaque. */
    typedef struct WOLFSSH_DIR {
        DIR* dir;
        void* heap;
        void* ctx;
    } WOLFSSH_DIR;

    /* How wolfSSH knows file stats. */
    typedef struct WOLFSSH_FILE_STAT {
        struct stat stat;
    } WOLFSSH_FILE_STAT;

    /* How wolfSSH knows file modes. */
    typedef struct WOLFSSH_FILE_MODE {
        mode_t mode;
    } WOLFSSH_FILE_MODE;

    #define WOLFSSH_SEEK_SET SEEK_SET
    #define WOLFSSH_SEEK_CUR SEEK_CUR
    #define WOLFSSH_SEEK_END SEEK_END

#endif

/* How wolfSSH knows offsets. Platform independent. */
typedef struct WOLFSSH_OFFSET {
    word32 offset[2]; /* low word, high word */
} WOLFSSH_OFFSET;

/* How wolfSSH knows sizes. Platform independent. */
typedef struct WOLFSSH_SIZE {
    word32 size;
} WOLFSSH_SIZE;


/* Lifecycle.
 *
 * A WOLFSSH_FILE may be allocated on the heap with wolfSSH_FILE_new or
 * declared on the stack. Either way, wolfSSH_FILE_init must be called
 * before wolfSSH_FILE_open; wolfSSH_FILE_new calls it internally. The
 * ctx pointer is for backends with a filesystem context separate from
 * the file handle. wolfSSH_FILE_close must be called before
 * wolfSSH_FILE_delete. A closed WOLFSSH_FILE is reusable with another
 * wolfSSH_FILE_open. */
WOLFSSH_API WOLFSSH_FILE* wolfSSH_FILE_new(void* heap);
WOLFSSH_API void wolfSSH_FILE_delete(WOLFSSH_FILE* f);
WOLFSSH_API int wolfSSH_FILE_init(WOLFSSH_FILE* f, void* ctx);

/* File I/O. */
WOLFSSH_API int wolfSSH_FILE_open(WOLFSSH_FILE* f,
        const char* path, const char* mode);
WOLFSSH_API int wolfSSH_FILE_close(WOLFSSH_FILE* f);
WOLFSSH_API int wolfSSH_FILE_read(WOLFSSH_FILE* f,
        void* ptr, WOLFSSH_SIZE size, WOLFSSH_SIZE nitems,
        WOLFSSH_SIZE* out);
WOLFSSH_API int wolfSSH_FILE_write(WOLFSSH_FILE* f,
        const void* ptr, WOLFSSH_SIZE size, WOLFSSH_SIZE nitems,
        WOLFSSH_SIZE* out);
WOLFSSH_API int wolfSSH_FILE_seek(WOLFSSH_FILE* f,
        WOLFSSH_OFFSET offset, int whence);
WOLFSSH_API int wolfSSH_FILE_tell(WOLFSSH_FILE* f,
        WOLFSSH_OFFSET* offset);
WOLFSSH_API int wolfSSH_FILE_rewind(WOLFSSH_FILE* f);
WOLFSSH_API int wolfSSH_FILE_flush(WOLFSSH_FILE* f);
WOLFSSH_API int wolfSSH_FILE_fgets(WOLFSSH_FILE* f,
        char* s, word32 sSz);
WOLFSSH_API int wolfSSH_FILE_fputs(WOLFSSH_FILE* f,
        const char* s);

/* Directories. wolfSSH_FILE_readdir copies the next entry's name into
 * name and returns WS_SUCCESS, or returns WS_EOF when the directory is
 * exhausted. */
WOLFSSH_API int wolfSSH_FILE_opendir(WOLFSSH_DIR* d,
        const char* path, void* heap);
WOLFSSH_API int wolfSSH_FILE_readdir(WOLFSSH_DIR* d,
        char* name, word32 nameSz);
WOLFSSH_API int wolfSSH_FILE_closedir(WOLFSSH_DIR* d);
WOLFSSH_API int wolfSSH_FILE_mkdir(const char* path,
        WOLFSSH_FILE_MODE mode);
WOLFSSH_API int wolfSSH_FILE_rmdir(const char* path);
WOLFSSH_API int wolfSSH_FILE_chdir(const char* path);
WOLFSSH_API int wolfSSH_FILE_getcwd(char* buf, word32 bufSz);

/* File operations. */
WOLFSSH_API int wolfSSH_FILE_remove(const char* path);
WOLFSSH_API int wolfSSH_FILE_rename(const char* oldPath,
        const char* newPath);
WOLFSSH_API int wolfSSH_FILE_truncate(const char* path,
        WOLFSSH_OFFSET length);
WOLFSSH_API int wolfSSH_FILE_ftruncate(WOLFSSH_FILE* f,
        WOLFSSH_OFFSET length);

/* Metadata and attributes. Time values are seconds since
 * 1970-01-01 UTC; backends convert to and from their native format.
 * wolfSSH_FILE_stat follows symlinks, wolfSSH_FILE_lstat does not. */
WOLFSSH_API int wolfSSH_FILE_stat(const char* path,
        WOLFSSH_FILE_STAT* st);
WOLFSSH_API int wolfSSH_FILE_lstat(const char* path,
        WOLFSSH_FILE_STAT* st);
WOLFSSH_API int wolfSSH_FILE_fstat(WOLFSSH_FILE* f,
        WOLFSSH_FILE_STAT* st);
WOLFSSH_API int wolfSSH_FILE_chmod(const char* path,
        WOLFSSH_FILE_MODE mode);
WOLFSSH_API int wolfSSH_FILE_fchmod(WOLFSSH_FILE* f,
        WOLFSSH_FILE_MODE mode);
WOLFSSH_API int wolfSSH_FILE_chown(const char* path,
        word32 uid, word32 gid);
WOLFSSH_API int wolfSSH_FILE_settime(const char* path,
        word32 atime, word32 mtime);
WOLFSSH_API int wolfSSH_FILE_fsettime(WOLFSSH_FILE* f,
        word32 atime, word32 mtime);

/* Links and paths. */
WOLFSSH_API int wolfSSH_FILE_readlink(const char* path,
        char* buf, word32 bufSz);
WOLFSSH_API int wolfSSH_FILE_symlink(const char* target,
        const char* linkPath);
WOLFSSH_API int wolfSSH_FILE_realpath(const char* path,
        char* buf, word32 bufSz);

#ifdef __cplusplus
}
#endif

#endif /* WOLFSSH_WOLFSSH_FILE_H */
