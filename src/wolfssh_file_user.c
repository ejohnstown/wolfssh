/* wolfssh_file_user.c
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
 * The user backend of the wolfssh_file module, for NO_FILESYSTEM builds.
 * Every function is a stub that returns WS_UNIMPLEMENTED_E. This file is
 * also the template for new backends: implement these functions for the
 * platform in a new wolfssh_file_<backend>.c.
 */


#ifdef HAVE_CONFIG_H
    #include <config.h>
#endif

#include <wolfssh/wolfssh_file.h>
#include <wolfssh/port.h>
#include <wolfssh/error.h>


/* File I/O. */

int wolfSSH_FILE_open(WOLFSSH_FILE* f, const char* path, const char* mode)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(mode);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_close(WOLFSSH_FILE* f)
{
    WOLFSSH_UNUSED(f);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_read(WOLFSSH_FILE* f,
        void* ptr, WOLFSSH_SIZE size, WOLFSSH_SIZE nitems,
        WOLFSSH_SIZE* out)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(ptr);
    WOLFSSH_UNUSED(size);
    WOLFSSH_UNUSED(nitems);
    WOLFSSH_UNUSED(out);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_write(WOLFSSH_FILE* f,
        const void* ptr, WOLFSSH_SIZE size, WOLFSSH_SIZE nitems,
        WOLFSSH_SIZE* out)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(ptr);
    WOLFSSH_UNUSED(size);
    WOLFSSH_UNUSED(nitems);
    WOLFSSH_UNUSED(out);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_seek(WOLFSSH_FILE* f, WOLFSSH_OFFSET offset, int whence)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(offset);
    WOLFSSH_UNUSED(whence);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_tell(WOLFSSH_FILE* f, WOLFSSH_OFFSET* offset)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(offset);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_rewind(WOLFSSH_FILE* f)
{
    WOLFSSH_UNUSED(f);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_flush(WOLFSSH_FILE* f)
{
    WOLFSSH_UNUSED(f);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_fgets(WOLFSSH_FILE* f, char* s, word32 sSz)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(s);
    WOLFSSH_UNUSED(sSz);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_fputs(WOLFSSH_FILE* f, const char* s)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(s);

    return WS_UNIMPLEMENTED_E;
}


/* Directories. */

int wolfSSH_FILE_opendir(WOLFSSH_DIR* d, const char* path, void* heap)
{
    WOLFSSH_UNUSED(d);
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(heap);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_readdir(WOLFSSH_DIR* d, char* name, word32 nameSz)
{
    WOLFSSH_UNUSED(d);
    WOLFSSH_UNUSED(name);
    WOLFSSH_UNUSED(nameSz);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_closedir(WOLFSSH_DIR* d)
{
    WOLFSSH_UNUSED(d);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_mkdir(const char* path, WOLFSSH_FILE_MODE mode)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(mode);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_rmdir(const char* path)
{
    WOLFSSH_UNUSED(path);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_chdir(const char* path)
{
    WOLFSSH_UNUSED(path);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_getcwd(char* buf, word32 bufSz)
{
    WOLFSSH_UNUSED(buf);
    WOLFSSH_UNUSED(bufSz);

    return WS_UNIMPLEMENTED_E;
}


/* File operations. */

int wolfSSH_FILE_remove(const char* path)
{
    WOLFSSH_UNUSED(path);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_rename(const char* oldPath, const char* newPath)
{
    WOLFSSH_UNUSED(oldPath);
    WOLFSSH_UNUSED(newPath);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_truncate(const char* path, WOLFSSH_OFFSET length)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(length);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_ftruncate(WOLFSSH_FILE* f, WOLFSSH_OFFSET length)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(length);

    return WS_UNIMPLEMENTED_E;
}


/* Metadata and attributes. */

int wolfSSH_FILE_stat(const char* path, WOLFSSH_FILE_STAT* st)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(st);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_lstat(const char* path, WOLFSSH_FILE_STAT* st)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(st);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_fstat(WOLFSSH_FILE* f, WOLFSSH_FILE_STAT* st)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(st);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_chmod(const char* path, WOLFSSH_FILE_MODE mode)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(mode);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_fchmod(WOLFSSH_FILE* f, WOLFSSH_FILE_MODE mode)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(mode);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_chown(const char* path, word32 uid, word32 gid)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(uid);
    WOLFSSH_UNUSED(gid);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_settime(const char* path, word32 atime, word32 mtime)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(atime);
    WOLFSSH_UNUSED(mtime);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_fsettime(WOLFSSH_FILE* f, word32 atime, word32 mtime)
{
    WOLFSSH_UNUSED(f);
    WOLFSSH_UNUSED(atime);
    WOLFSSH_UNUSED(mtime);

    return WS_UNIMPLEMENTED_E;
}


/* Links and paths. */

int wolfSSH_FILE_readlink(const char* path, char* buf, word32 bufSz)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(buf);
    WOLFSSH_UNUSED(bufSz);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_symlink(const char* target, const char* linkPath)
{
    WOLFSSH_UNUSED(target);
    WOLFSSH_UNUSED(linkPath);

    return WS_UNIMPLEMENTED_E;
}


int wolfSSH_FILE_realpath(const char* path, char* buf, word32 bufSz)
{
    WOLFSSH_UNUSED(path);
    WOLFSSH_UNUSED(buf);
    WOLFSSH_UNUSED(bufSz);

    return WS_UNIMPLEMENTED_E;
}
