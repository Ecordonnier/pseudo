/*
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Verify that *at() calls whose empty path names the descriptor itself
 * (AT_EMPTY_PATH) reach the fake database: fchownat() on a descriptor
 * must record the ownership change where stat() by name, fstatat() and
 * statx() with AT_EMPTY_PATH see it.
 */

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <linux/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

static int
check(const char *what, long long got, long long want)
{
    if (got != want) {
        fprintf(stderr, "%s: expected %lld, got %lld\n", what, want, got);
        return 2;
    }
    return 0;
}

int
main(void)
{
    static const char *file = "at-empty-path-file";
    static const char *file_opath = "at-empty-path-file-opath";
    struct stat st;
    struct statx sx;
    int fd, pfd, rc;

    unlink(file);
    unlink(file_opath);

    /* A regular descriptor: fchown would also work, but the caller
     * (uutils coreutils, among others) uses the empty-path form. */
    fd = open(file, O_CREAT | O_RDWR, 0644);
    if (fd < 0) {
        perror("open");
        return 1;
    }
    rc = fchownat(fd, "", 123, 456, AT_EMPTY_PATH);
    if (rc != 0) {
        if (errno == EINVAL)
            return 77; /* no AT_EMPTY_PATH support */
        perror("fchownat");
        return 1;
    }
    if (stat(file, &st) != 0) {
        perror("stat");
        return 1;
    }
    rc = check("fchownat uid seen by stat", st.st_uid, 123);
    if (rc)
        return rc;
    rc = check("fchownat gid seen by stat", st.st_gid, 456);
    if (rc)
        return rc;

    if (fstatat(fd, "", &st, AT_EMPTY_PATH) != 0) {
        perror("fstatat");
        return 1;
    }
    rc = check("fchownat uid seen by fstatat", st.st_uid, 123);
    if (rc)
        return rc;

    if (statx(fd, "", AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) != 0) {
        perror("statx");
        return 1;
    }
    rc = check("fchownat uid seen by statx", sx.stx_uid, 123);
    if (rc)
        return rc;

    /* A NULL path means the same as an empty one, but glibc passes it
     * through to the kernel instead of rewriting it to a path, so it
     * reaches the wrapper as-is. This is what Rust's standard library
     * does for the metadata of an open file. */
    if (statx(fd, NULL, AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) != 0) {
        perror("statx NULL");
        return 1;
    }
    rc = check("fchownat uid seen by statx NULL", sx.stx_uid, 123);
    if (rc)
        return rc;

    /* An O_PATH descriptor: fchown refuses it, only the empty-path
     * form can change its ownership. */
    fd = open(file_opath, O_CREAT | O_RDWR, 0644);
    if (fd < 0) {
        perror("open");
        return 1;
    }
    close(fd);
    pfd = open(file_opath, O_PATH);
    if (pfd < 0) {
        perror("open O_PATH");
        return 1;
    }
    if (fchownat(pfd, "", 123, 456, AT_EMPTY_PATH) != 0) {
        perror("fchownat O_PATH");
        return 1;
    }
    if (stat(file_opath, &st) != 0) {
        perror("stat");
        return 1;
    }
    rc = check("fchownat O_PATH uid seen by stat", st.st_uid, 123);
    if (rc)
        return rc;

    /* A descriptor opened by a raw syscall, bypassing the wrappers,
     * as Rust programs using raw syscalls do: the descriptor table has
     * no path for it, so the empty path has to be resolved some other
     * way. */
    fd = syscall(SYS_openat, AT_FDCWD, file, O_RDONLY);
    if (fd < 0) {
        perror("raw openat");
        return 1;
    }
    if (statx(fd, "", AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) != 0) {
        perror("statx raw fd");
        return 1;
    }
    rc = check("statx raw fd uid", sx.stx_uid, 123);
    if (rc)
        return rc;
    if (statx(fd, NULL, AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) != 0) {
        perror("statx raw fd NULL");
        return 1;
    }
    rc = check("statx raw fd NULL uid", sx.stx_uid, 123);
    if (rc)
        return rc;

    /* A descriptor with no path at all: a pipe. The kernel's name for
     * it (pipe:[...]) does not start with '/', so no database path can
     * be resolved; the calls must still succeed, and quietly (the
     * wrapper script fails on the error this used to print). */
    int pipefd[2];
    if (pipe(pipefd) != 0) {
        perror("pipe");
        return 1;
    }
    if (statx(pipefd[0], "", AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) != 0) {
        perror("statx pipe");
        return 1;
    }
    if (statx(pipefd[0], NULL, AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) != 0) {
        perror("statx pipe NULL");
        return 1;
    }
    close(pipefd[0]);
    close(pipefd[1]);

    close(fd);
    close(pfd);
    unlink(file);
    unlink(file_opath);
    return 0;
}
