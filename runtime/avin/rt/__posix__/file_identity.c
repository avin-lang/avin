/* Which file an open descriptor names, for `avin.fs`'s file locks: a lock is worth holding only while
 * the path it was asked for still names the file it is on. The inode and the device are those
 * `sysl.fs.metadata` reads for a path, the same bits in the same order.
 */

#include <errno.h>
#include <stdint.h>
#include <sys/stat.h>

/* The inode and the device of the file `fd` is open on: 0, or -errno. */
int32_t avin_rt_file_identity(int32_t fd, int64_t *inode, int64_t *device) {
    struct stat st;
    if (fstat(fd, &st) != 0) return -(int32_t)errno;
    *inode = (int64_t)st.st_ino;
    *device = (int64_t)st.st_dev;
    return 0;
}
