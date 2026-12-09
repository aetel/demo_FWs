#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

extern char end[];
extern char _estack[];
static char *brk;

/* The heap grows up to 2 KiB under the top of RAM, where the stack ends */
void *_sbrk(ptrdiff_t inc) {
	char *prev, *limit = (char *)((size_t)_estack - 0x800);

	if (brk == NULL) {
		brk = end;
	}
	if (brk + inc > limit) {
		errno = ENOMEM;
		return (void *)-1;
	}
	prev = brk;
	brk += inc;
	return prev;
}

int _close(int fd) {
	(void)fd;
	errno = EBADF;
	return -1;
}

int _lseek(int fd, int off, int whence) {
	(void)fd;
	(void)off;
	(void)whence;
	return 0;
}

int _read(int fd, char *buf, int len) {
	(void)fd;
	(void)buf;
	(void)len;
	return 0;
}

int _write(int fd, const char *buf, int len) {
	(void)fd;
	(void)buf;
	return len;
}

int _fstat(int fd, struct stat *st) {
	(void)fd;
	st->st_mode = S_IFCHR;
	return 0;
}

int _isatty(int fd) {
	(void)fd;
	return 1;
}

int _getpid(void) {
	return 1;
}

int _kill(int pid, int sig) {
	(void)pid;
	(void)sig;
	errno = EINVAL;
	return -1;
}
