#define _GNU_SOURCE
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <link.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <unistd.h>

#ifndef __NR_memfd_create
#if defined(__x86_64__)
#define __NR_memfd_create 319
#elif defined(__aarch64__)
#define __NR_memfd_create 279
#elif defined(__i386__)
#define __NR_memfd_create 356
#elif defined(__arm__)
#define __NR_memfd_create 385
#endif
#endif

#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001U
#endif

static pthread_mutex_t g_hook_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_fake_dir[512] = {0};

static const char *FAKE_CPUINFO =
    "Processor\t: AArch64 Processor rev 1 (aarch64)\n"
    "processor\t: 0\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd80\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 1\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd80\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 2\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd81\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 3\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd81\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 4\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd81\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 5\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd81\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 6\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd81\n"
    "CPU revision\t: 1\n\n"
    "processor\t: 7\n"
    "BogoMIPS\t: 38.40\n"
    "Features\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 sm3 sm4 asimddp sha512 sve asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp sve2 sveaes svepmull svebitperm svesha3 svesm4 flagm2 frint svei8mm svebf16 i8mm bf16 dgh bti\n"
    "CPU implementer\t: 0x41\n"
    "CPU architecture: 8\n"
    "CPU variant\t: 0x0\n"
    "CPU part\t: 0xd82\n"
    "CPU revision\t: 1\n\n"
    "Hardware\t: Qualcomm Technologies, Inc PINEAPPLE\n";

static const char *match_fake_content(const char *path, char *buf, size_t bufsz, const char **out_key) {
    if (!path) return NULL;
    if (strcmp(path, "/proc/cpuinfo") == 0) {
        *out_key = "cpuinfo";
        return FAKE_CPUINFO;
    }
    const char *cpu_prefix = "/sys/devices/system/cpu/";
    size_t pfx_len = strlen(cpu_prefix);
    if (strncmp(path, cpu_prefix, pfx_len) != 0) return NULL;
    const char *rel = path + pfx_len;

    if (strcmp(rel, "present") == 0 || strcmp(rel, "possible") == 0 || strcmp(rel, "online") == 0) {
        *out_key = rel;
        return "0-7\n";
    }
    if (strcmp(rel, "offline") == 0) {
        *out_key = "offline";
        return "\n";
    }
    if (strcmp(rel, "kernel_max") == 0) {
        *out_key = "kernel_max";
        return "7\n";
    }
    if (strncmp(rel, "cpu", 3) == 0 && rel[3] >= '0' && rel[3] <= '7' && rel[4] == '/') {
        int cpu = rel[3] - '0';
        const char *sub = rel + 5;
        if (strcmp(sub, "online") == 0) {
            *out_key = "one";
            return "1\n";
        }
        if (strcmp(sub, "cpufreq/scaling_governor") == 0) {
            *out_key = "gov";
            return "schedutil\n";
        }
        if (strcmp(sub, "cpufreq/scaling_available_governors") == 0) {
            *out_key = "govs";
            return "conservative ondemand userspace powersave performance schedutil\n";
        }
        if (strcmp(sub, "cpufreq/cpuinfo_min_freq") == 0 || strcmp(sub, "cpufreq/scaling_min_freq") == 0) {
            int f = (cpu <= 1) ? 326400 : (cpu <= 4 ? 595200 : (cpu <= 6 ? 480000 : 672000));
            snprintf(buf, bufsz, "%d\n", f);
            snprintf((char *)(buf + bufsz / 2), bufsz / 2, "min_%d", cpu);
            *out_key = buf + bufsz / 2;
            return buf;
        }
        if (strcmp(sub, "cpufreq/cpuinfo_max_freq") == 0 || strcmp(sub, "cpufreq/scaling_max_freq") == 0) {
            int f = (cpu <= 1) ? 2265600 : (cpu <= 4 ? 3148800 : (cpu <= 6 ? 2956800 : 3302400));
            snprintf(buf, bufsz, "%d\n", f);
            snprintf((char *)(buf + bufsz / 2), bufsz / 2, "max_%d", cpu);
            *out_key = buf + bufsz / 2;
            return buf;
        }
        if (strcmp(sub, "cpufreq/scaling_cur_freq") == 0 || strcmp(sub, "cpufreq/cpuinfo_cur_freq") == 0) {
            int f = (cpu <= 1) ? 1516800 : (cpu <= 4 ? 2112000 : (cpu <= 6 ? 1996800 : 2496000));
            snprintf(buf, bufsz, "%d\n", f);
            snprintf((char *)(buf + bufsz / 2), bufsz / 2, "cur_%d", cpu);
            *out_key = buf + bufsz / 2;
            return buf;
        }
        if (strcmp(sub, "topology/physical_package_id") == 0) {
            *out_key = "zero";
            return "0\n";
        }
        if (strcmp(sub, "topology/core_id") == 0 ||
            strcmp(sub, "topology/thread_siblings_list") == 0 ||
            strcmp(sub, "topology/core_cpus_list") == 0) {
            snprintf(buf, bufsz, "%d\n", cpu);
            snprintf((char *)(buf + bufsz / 2), bufsz / 2, "id_%d", cpu);
            *out_key = buf + bufsz / 2;
            return buf;
        }
        if (strcmp(sub, "topology/core_siblings_list") == 0 ||
            strcmp(sub, "topology/package_cpus_list") == 0) {
            *out_key = "all8";
            return "0-7\n";
        }
    }
    return NULL;
}

static int remap_fake_cpu_path(const char *path, char *out, size_t outsz) {
    const char *cpu_prefix = "/sys/devices/system/cpu/";
    size_t pfx_len = strlen(cpu_prefix);
    if (!path || strncmp(path, cpu_prefix, pfx_len) != 0) return 0;
    const char *rel = path + pfx_len;
    if (strncmp(rel, "cpu", 3) == 0 && rel[3] >= '4' && rel[3] <= '7' &&
        (rel[4] == '\0' || rel[4] == '/')) {
        snprintf(out, outsz, "%scpu0%s", cpu_prefix, rel + 4);
        return 1;
    }
    return 0;
}

static int open_fake_fd(const char *content, const char *key) {
    size_t len = strlen(content);
    int fd = (int)syscall(__NR_memfd_create, key ? key : "as", MFD_CLOEXEC);
    if (fd >= 0) {
        size_t off = 0;
        while (off < len) {
            ssize_t w = write(fd, content + off, len - off);
            if (w <= 0) break;
            off += (size_t)w;
        }
        lseek(fd, 0, SEEK_SET);
        return fd;
    }
    if (g_fake_dir[0] && key) {
        char fpath[640];
        snprintf(fpath, sizeof(fpath), "%s/%s", g_fake_dir, key);
        int wfd = open(fpath, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (wfd >= 0) {
            size_t off = 0;
            while (off < len) {
                ssize_t w = write(wfd, content + off, len - off);
                if (w <= 0) break;
                off += (size_t)w;
            }
            close(wfd);
        }
        return open(fpath, O_RDONLY | O_CLOEXEC);
    }
    return -1;
}

static int my_open(const char *pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    char buf[256];
    const char *key = NULL;
    const char *content = match_fake_content(pathname, buf, sizeof(buf), &key);
    if (content && (flags & O_ACCMODE) == O_RDONLY) {
        int fd = open_fake_fd(content, key);
        if (fd >= 0) return fd;
    }
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return (flags & O_CREAT) ? open(pathname, flags, mode) : open(pathname, flags);
}

static int my_open_2(const char *pathname, int flags) {
    return my_open(pathname, flags);
}

static int my_openat(int dirfd, const char *pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    char buf[256];
    const char *key = NULL;
    const char *content = match_fake_content(pathname, buf, sizeof(buf), &key);
    if (content && (flags & O_ACCMODE) == O_RDONLY) {
        int fd = open_fake_fd(content, key);
        if (fd >= 0) return fd;
    }
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return (flags & O_CREAT) ? openat(dirfd, pathname, flags, mode) : openat(dirfd, pathname, flags);
}

static int my_openat_2(int dirfd, const char *pathname, int flags) {
    return my_openat(dirfd, pathname, flags);
}

static FILE *my_fopen(const char *pathname, const char *mode) {
    char buf[256];
    const char *key = NULL;
    const char *content = match_fake_content(pathname, buf, sizeof(buf), &key);
    if (content && mode && mode[0] == 'r') {
        int fd = open_fake_fd(content, key);
        if (fd >= 0) {
            FILE *fp = fdopen(fd, mode);
            if (fp) return fp;
            close(fd);
        }
    }
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return fopen(pathname, mode);
}

static int my_access(const char *pathname, int mode) {
    char buf[256];
    const char *key = NULL;
    if (match_fake_content(pathname, buf, sizeof(buf), &key)) {
        return (mode & W_OK) ? -1 : 0;
    }
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return access(pathname, mode);
}

static int my_faccessat(int dirfd, const char *pathname, int mode, int flags) {
    char buf[256];
    const char *key = NULL;
    if (match_fake_content(pathname, buf, sizeof(buf), &key)) {
        return (mode & W_OK) ? -1 : 0;
    }
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return faccessat(dirfd, pathname, mode, flags);
}

static int my_stat(const char *pathname, struct stat *st) {
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return stat(pathname, st);
}

static int my_lstat(const char *pathname, struct stat *st) {
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return lstat(pathname, st);
}

static int my_fstatat(int dirfd, const char *pathname, struct stat *st, int flags) {
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return fstatat(dirfd, pathname, st, flags);
}

#if !defined(__LP64__)
static int my_stat64(const char *pathname, struct stat64 *st) {
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return stat64(pathname, st);
}

static int my_lstat64(const char *pathname, struct stat64 *st) {
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return lstat64(pathname, st);
}

static int my_fstatat64(int dirfd, const char *pathname, struct stat64 *st, int flags) {
    char remapped[512];
    if (remap_fake_cpu_path(pathname, remapped, sizeof(remapped))) {
        pathname = remapped;
    }
    return fstatat64(dirfd, pathname, st, flags);
}
#endif

static long my_sysconf(int name) {
    if (name == _SC_NPROCESSORS_CONF || name == _SC_NPROCESSORS_ONLN) {
        return 8;
    }
    return sysconf(name);
}

static int my_uname(struct utsname *buf) {
    int r = uname(buf);
    if (r == 0 && buf) {
        snprintf(buf->machine, sizeof(buf->machine), "%s", "aarch64");
    }
    return r;
}

static int (*real_prop_get)(const char *, char *) = NULL;
static int my_system_property_get(const char *name, char *value) {
    if (name && value) {
        const char *rep = NULL;
        if (strcmp(name, "ro.product.cpu.abi") == 0) rep = "arm64-v8a";
        else if (strcmp(name, "ro.product.cpu.abilist") == 0) rep = "arm64-v8a,armeabi-v7a,armeabi";
        else if (strcmp(name, "ro.product.cpu.abilist64") == 0) rep = "arm64-v8a";
        else if (strcmp(name, "ro.product.cpu.abilist32") == 0) rep = "armeabi-v7a,armeabi";
        else if (strcmp(name, "ro.board.platform") == 0 || strcmp(name, "ro.product.board") == 0) rep = "pineapple";
        else if (strcmp(name, "ro.hardware") == 0) rep = "qcom";
        else if (strcmp(name, "ro.soc.model") == 0) rep = "SM8650";
        else if (strcmp(name, "ro.soc.manufacturer") == 0) rep = "QTI";
        if (rep) {
            size_t n = strlen(rep);
            if (n > 91) n = 91;
            memcpy(value, rep, n);
            value[n] = '\0';
            return (int)n;
        }
    }
    if (!real_prop_get) {
        real_prop_get = (int (*)(const char *, char *))dlsym(RTLD_DEFAULT, "__system_property_get");
    }
    return real_prop_get ? real_prop_get(name, value) : 0;
}

static const uint8_t *(*real_glGetString)(uint32_t) = NULL;
static const uint8_t *my_glGetString(uint32_t name) {
    if (name == 0x1F00U) return (const uint8_t *)"Qualcomm";
    if (name == 0x1F01U) return (const uint8_t *)"Adreno (TM) 750";
    if (!real_glGetString) {
        void *h = dlopen("libGLESv2.so", RTLD_NOLOAD);
        if (h) real_glGetString = (const uint8_t *(*)(uint32_t))dlsym(h, "glGetString");
    }
    return real_glGetString ? real_glGetString(name) : NULL;
}

static void hook_all_modules(void);

static void *my_dlopen(const char *filename, int flag) {
    void *res = dlopen(filename, flag);
    if (res) hook_all_modules();
    return res;
}

static void *(*real_android_dlopen_ext)(const char *, int, const void *) = NULL;
static void *my_android_dlopen_ext(const char *filename, int flags, const void *extinfo) {
    if (!real_android_dlopen_ext) {
        real_android_dlopen_ext = (void *(*)(const char *, int, const void *))
            dlsym(RTLD_DEFAULT, "android_dlopen_ext");
    }
    void *res = real_android_dlopen_ext ? real_android_dlopen_ext(filename, flags, extinfo) : NULL;
    if (res) hook_all_modules();
    return res;
}

typedef struct {
    const char *sym;
    void *replacement;
} HookEntry;

static const HookEntry HOOKS[] = {
    {"open", (void *)my_open},
    {"open64", (void *)my_open},
    {"__open_2", (void *)my_open_2},
    {"openat", (void *)my_openat},
    {"openat64", (void *)my_openat},
    {"__openat_2", (void *)my_openat_2},
    {"fopen", (void *)my_fopen},
    {"fopen64", (void *)my_fopen},
    {"access", (void *)my_access},
    {"faccessat", (void *)my_faccessat},
    {"stat", (void *)my_stat},
    {"lstat", (void *)my_lstat},
    {"fstatat", (void *)my_fstatat},
#if defined(__LP64__)
    {"stat64", (void *)my_stat},
    {"lstat64", (void *)my_lstat},
    {"fstatat64", (void *)my_fstatat},
#else
    {"stat64", (void *)my_stat64},
    {"lstat64", (void *)my_lstat64},
    {"fstatat64", (void *)my_fstatat64},
#endif
    {"sysconf", (void *)my_sysconf},
    {"uname", (void *)my_uname},
    {"__system_property_get", (void *)my_system_property_get},
    {"glGetString", (void *)my_glGetString},
    {"dlopen", (void *)my_dlopen},
    {"android_dlopen_ext", (void *)my_android_dlopen_ext},
};

static int should_hook_lib(const char *name) {
    if (!name || !name[0]) return 0;
    if (strstr(name, "libauroraspoof.so") != NULL) return 0;
    const char *base = strrchr(name, '/');
    base = base ? base + 1 : name;
    if (strcmp(base, "libjavacore.so") == 0 || strcmp(base, "libopenjdk.so") == 0) {
        return 1;
    }
    if ((strncmp(name, "/data/app/", 10) == 0 ||
         strncmp(name, "/data/data/", 11) == 0 ||
         strncmp(name, "/data/user/", 11) == 0) &&
        strstr(name, "io.aurora.spoof") == NULL) {
        return 1;
    }
    return 0;
}

static void patch_got_slot(void **slot, void *replacement) {
    if (!slot || *slot == replacement) return;
    long pgsz = sysconf(_SC_PAGESIZE);
    if (pgsz <= 0) pgsz = 4096;
    uintptr_t page = (uintptr_t)slot & ~((uintptr_t)pgsz - 1);
    if (mprotect((void *)page, (size_t)pgsz, PROT_READ | PROT_WRITE) == 0) {
        *slot = replacement;
    }
}

static void *find_replacement(const char *sym_name) {
    if (!sym_name) return NULL;
    for (size_t i = 0; i < sizeof(HOOKS) / sizeof(HOOKS[0]); i++) {
        if (strcmp(sym_name, HOOKS[i].sym) == 0) return HOOKS[i].replacement;
    }
    return NULL;
}

static int is_got_reloc_type(uint32_t type) {
#if defined(__x86_64__)
    return type == R_X86_64_JUMP_SLOT || type == R_X86_64_GLOB_DAT;
#elif defined(__aarch64__)
    return type == R_AARCH64_JUMP_SLOT || type == R_AARCH64_GLOB_DAT;
#elif defined(__i386__)
    return type == R_386_JMP_SLOT || type == R_386_GLOB_DAT;
#elif defined(__arm__)
    return type == R_ARM_JUMP_SLOT || type == R_ARM_GLOB_DAT;
#else
    (void)type;
    return 0;
#endif
}

static int phdr_callback(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size;
    (void)data;
    if (!info || !info->dlpi_phdr || !should_hook_lib(info->dlpi_name)) return 0;

    ElfW(Addr) base = info->dlpi_addr;
    const ElfW(Dyn) *dyn = NULL;
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
            dyn = (const ElfW(Dyn) *)(base + info->dlpi_phdr[i].p_vaddr);
            break;
        }
    }
    if (!dyn) return 0;

    const ElfW(Sym) *symtab = NULL;
    const char *strtab = NULL;
    ElfW(Addr) jmprel = 0;
    size_t jmprel_sz = 0;
    ElfW(Sword) pltrel_type = DT_RELA;
    ElfW(Addr) rela_addr = 0;
    size_t rela_sz = 0;
    ElfW(Addr) rel_addr = 0;
    size_t rel_sz = 0;

    for (const ElfW(Dyn) *d = dyn; d->d_tag != DT_NULL; d++) {
        ElfW(Addr) ptr = d->d_un.d_ptr;
        ElfW(Addr) biased = (ptr < base) ? (base + ptr) : ptr;
        switch (d->d_tag) {
            case DT_SYMTAB: symtab = (const ElfW(Sym) *)biased; break;
            case DT_STRTAB: strtab = (const char *)biased; break;
            case DT_JMPREL: jmprel = biased; break;
            case DT_PLTRELSZ: jmprel_sz = (size_t)d->d_un.d_val; break;
            case DT_PLTREL: pltrel_type = (ElfW(Sword))d->d_un.d_val; break;
            case DT_RELA: rela_addr = biased; break;
            case DT_RELASZ: rela_sz = (size_t)d->d_un.d_val; break;
            case DT_REL: rel_addr = biased; break;
            case DT_RELSZ: rel_sz = (size_t)d->d_un.d_val; break;
            default: break;
        }
    }
    if (!symtab || !strtab) return 0;

    if (jmprel && jmprel_sz) {
        if (pltrel_type == DT_RELA) {
            size_t cnt = jmprel_sz / sizeof(ElfW(Rela));
            const ElfW(Rela) *r = (const ElfW(Rela) *)jmprel;
            for (size_t i = 0; i < cnt; i++) {
#if defined(__LP64__)
                uint32_t sym_idx = (uint32_t)ELF64_R_SYM(r[i].r_info);
                uint32_t r_type = (uint32_t)ELF64_R_TYPE(r[i].r_info);
#else
                uint32_t sym_idx = (uint32_t)ELF32_R_SYM(r[i].r_info);
                uint32_t r_type = (uint32_t)ELF32_R_TYPE(r[i].r_info);
#endif
                if (!is_got_reloc_type(r_type)) continue;
                void *rep = find_replacement(strtab + symtab[sym_idx].st_name);
                if (rep) patch_got_slot((void **)(base + r[i].r_offset), rep);
            }
        } else {
            size_t cnt = jmprel_sz / sizeof(ElfW(Rel));
            const ElfW(Rel) *r = (const ElfW(Rel) *)jmprel;
            for (size_t i = 0; i < cnt; i++) {
#if defined(__LP64__)
                uint32_t sym_idx = (uint32_t)ELF64_R_SYM(r[i].r_info);
                uint32_t r_type = (uint32_t)ELF64_R_TYPE(r[i].r_info);
#else
                uint32_t sym_idx = (uint32_t)ELF32_R_SYM(r[i].r_info);
                uint32_t r_type = (uint32_t)ELF32_R_TYPE(r[i].r_info);
#endif
                if (!is_got_reloc_type(r_type)) continue;
                void *rep = find_replacement(strtab + symtab[sym_idx].st_name);
                if (rep) patch_got_slot((void **)(base + r[i].r_offset), rep);
            }
        }
    }

    if (rela_addr && rela_sz) {
        size_t cnt = rela_sz / sizeof(ElfW(Rela));
        const ElfW(Rela) *r = (const ElfW(Rela) *)rela_addr;
        for (size_t i = 0; i < cnt; i++) {
#if defined(__LP64__)
            uint32_t sym_idx = (uint32_t)ELF64_R_SYM(r[i].r_info);
            uint32_t r_type = (uint32_t)ELF64_R_TYPE(r[i].r_info);
#else
            uint32_t sym_idx = (uint32_t)ELF32_R_SYM(r[i].r_info);
            uint32_t r_type = (uint32_t)ELF32_R_TYPE(r[i].r_info);
#endif
            if (!is_got_reloc_type(r_type)) continue;
            void *rep = find_replacement(strtab + symtab[sym_idx].st_name);
            if (rep) patch_got_slot((void **)(base + r[i].r_offset), rep);
        }
    }

    if (rel_addr && rel_sz) {
        size_t cnt = rel_sz / sizeof(ElfW(Rel));
        const ElfW(Rel) *r = (const ElfW(Rel) *)rel_addr;
        for (size_t i = 0; i < cnt; i++) {
#if defined(__LP64__)
            uint32_t sym_idx = (uint32_t)ELF64_R_SYM(r[i].r_info);
            uint32_t r_type = (uint32_t)ELF64_R_TYPE(r[i].r_info);
#else
            uint32_t sym_idx = (uint32_t)ELF32_R_SYM(r[i].r_info);
            uint32_t r_type = (uint32_t)ELF32_R_TYPE(r[i].r_info);
#endif
            if (!is_got_reloc_type(r_type)) continue;
            void *rep = find_replacement(strtab + symtab[sym_idx].st_name);
            if (rep) patch_got_slot((void **)(base + r[i].r_offset), rep);
        }
    }

    return 0;
}

static void hook_all_modules(void) {
    pthread_mutex_lock(&g_hook_lock);
    dl_iterate_phdr(phdr_callback, NULL);
    pthread_mutex_unlock(&g_hook_lock);
}

JNIEXPORT void JNICALL
Java_io_aurora_spoof_AuroraHook_nativeInit(JNIEnv *env, jclass clazz, jstring fakeDir) {
    (void)clazz;
    if (fakeDir) {
        const char *s = (*env)->GetStringUTFChars(env, fakeDir, NULL);
        if (s) {
            snprintf(g_fake_dir, sizeof(g_fake_dir), "%s", s);
            (*env)->ReleaseStringUTFChars(env, fakeDir, s);
            mkdir(g_fake_dir, 0700);
        }
    }
    hook_all_modules();
}

JNIEXPORT void JNICALL
Java_io_aurora_spoof_AuroraHook_nativeRefreshHooks(JNIEnv *env, jclass clazz) {
    (void)env;
    (void)clazz;
    hook_all_modules();
}
