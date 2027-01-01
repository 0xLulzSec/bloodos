/* Native UEFI stub for BloodOS: no GRUB.
 * Loads embedded kernel ELF to 0x100000, builds Multiboot2 info
 * (GOP framebuffer + ACPI RSDP + memory map), ExitBootServices,
 * jumps to kernel efi_entry (long mode) with MB2 magic/info. */
typedef unsigned long long u64;
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

extern unsigned char kernel_elf_start[];
extern unsigned char kernel_elf_end[];
__asm__(".section .rodata\n"
        ".global kernel_elf_start\n"
        "kernel_elf_start: .incbin \"build/bloodos.elf\"\n"
        ".global kernel_elf_end\n"
        "kernel_elf_end:\n");

static u64 *bs; /* BootServices table */
typedef u64 (*efi_fn)(void *, void *, void *, void *, void *);
static efi_fn bs_fn(int off) { return (efi_fn)bs[off / 8]; }

static void mem_copy(void *dst, const void *src, u64 n) {
    u8 *d = dst; const u8 *s = src;
    for (u64 i = 0; i < n; i++) d[i] = s[i];
}
static void mem_zero(void *dst, u64 n) {
    u8 *d = dst;
    for (u64 i = 0; i < n; i++) d[i] = 0;
}
static u64 rd64(const u8 *p, u64 off) { return *(const u64 *)(p + off); }
static u32 rd32(const u8 *p, u64 off) { return *(const u32 *)(p + off); }
static u16 rd16(const u8 *p, u64 off) { return *(const u16 *)(p + off); }

static u64 guid_eq(const u8 *a, const u8 *b) {
    for (int i = 0; i < 16; i++) if (a[i] != b[i]) return 0;
    return 1;
}
/* GOP GUID 9042a9de-23dc-4a38-96fb-7aded080516a (little-endian fields) */
static const u8 gop_guid[16] = {0xde,0xa9,0x42,0x90,0xdc,0x23,0x38,0x4a,
                                0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a};
/* ACPI 2.0 GUID 8868e871-e4f1-11d3-bc22-0080c73c8881 */
static const u8 acpi2_guid[16] = {0x71,0xe8,0x68,0x88,0xf1,0xe4,0xd3,0x11,
                                  0xbc,0x22,0x00,0x80,0xc7,0x3c,0x88,0x81};
/* ACPI 1.0 GUID eb9d2d30-2d88-11d3-9a16-0090273fc14d */
static const u8 acpi1_guid[16] = {0x30,0x2d,0x9d,0xeb,0x88,0x2d,0xd3,0x11,
                                  0x9a,0x16,0x00,0x90,0x27,0x3f,0xc1,0x4d};

u64 efi_main(void *image_handle, u64 *system_table) {
    bs = (u64 *)system_table[96 / 8];
    /* Locate GOP */
    void *gop = 0;
    bs_fn(320)((void *)gop_guid, 0, &gop, 0, 0);
    u64 fb_addr = 0, fb_pitch = 0, fb_w = 0, fb_h = 0, fb_red = 16;
    if (gop) {
        u8 *mode = (u8 *)rd64((u8 *)gop, 24);
        u8 *info = (u8 *)rd64(mode, 8);
        fb_w = rd32(info, 4);
        fb_h = rd32(info, 8);
        u32 fmt = rd32(info, 12);
        fb_red = fmt == 0 ? 0 : 16;
        fb_pitch = rd32(info, 32) * 4;
        fb_addr = rd64(mode, 24);
    }
    /* ACPI RSDP from configuration table */
    u64 ncfg = system_table[104 / 8];
    u8 *cfg = (u8 *)system_table[112 / 8];
    u8 *rsdp = 0;
    u64 rsdp_size = 36;
    for (u64 i = 0; i < ncfg; i++) {
        u8 *entry = cfg + i * 24;
        if (guid_eq(entry, acpi2_guid) || guid_eq(entry, acpi1_guid)) {
            rsdp = (u8 *)rd64(entry, 16);
            if (rsdp[15] >= 2) rsdp_size = rd32(rsdp, 20);
            if (guid_eq(entry, acpi2_guid)) break;
        }
    }
    /* Allocate kernel area at 0x100000 (AllocateAddress=2, type=2 loader data) */
    u64 kernel_addr = 0x100000;
    u64 kernel_pages = 4096; /* 16 MiB */
    bs_fn(40)((void *)2, (void *)2, (void *)kernel_pages, &kernel_addr, 0);
    /* Allocate MB2 info at 0x80000 */
    u64 info_addr = 0x80000;
    bs_fn(40)((void *)2, (void *)2, (void *)16, &info_addr, 0);
    /* Load ELF PT_LOAD segments */
    const u8 *elf = kernel_elf_start;
    u64 phoff = rd64(elf, 32);
    u16 phentsize = rd16(elf, 54);
    u16 phnum = rd16(elf, 56);
    for (int p = 0; p < phnum; p++) {
        const u8 *ph = elf + phoff + p * phentsize;
        if (rd32(ph, 0) != 1) continue;
        u64 off = rd64(ph, 8), vaddr = rd64(ph, 16);
        u64 filesz = rd64(ph, 32), memsz = rd64(ph, 40);
        mem_zero((void *)vaddr, memsz);
        mem_copy((void *)vaddr, elf + off, filesz);
    }
    /* Memory map */
    static u8 mmap_buf[16384];
    u64 mmap_size = sizeof mmap_buf, map_key = 0, desc_size = 0, desc_ver = 0;
    bs_fn(56)(&mmap_size, mmap_buf, &map_key, &desc_size, &desc_ver);
    /* Build MB2 info */
    u8 *info = (u8 *)info_addr;
    mem_zero(info, 65536);
    u64 pos = 8;
    /* framebuffer tag type 8 */
    if (fb_addr) {
        *(u32 *)(info + pos) = 8;
        *(u32 *)(info + pos + 4) = 38;
        *(u64 *)(info + pos + 8) = fb_addr;
        *(u32 *)(info + pos + 16) = (u32)fb_pitch;
        *(u32 *)(info + pos + 20) = (u32)fb_w;
        *(u32 *)(info + pos + 24) = (u32)fb_h;
        info[pos + 28] = 32;      /* bpp */
        info[pos + 29] = 1;       /* fb type RGB */
        info[pos + 32] = (u8)fb_red;
        info[pos + 33] = 8;
        info[pos + 34] = (u8)(fb_red == 0 ? 8 : 8);
        info[pos + 35] = 8;
        info[pos + 36] = (u8)(fb_red == 0 ? 16 : 0);
        info[pos + 37] = 8;
        pos += 40;
    }
    /* ACPI tag type 15 (2.0) or 14 */
    if (rsdp) {
        *(u32 *)(info + pos) = rsdp[15] >= 2 ? 15 : 14;
        *(u32 *)(info + pos + 4) = (u32)(8 + rsdp_size);
        mem_copy(info + pos + 8, rsdp, rsdp_size);
        pos += (8 + rsdp_size + 7) & ~7ULL;
    }
    /* memory map tag type 6 */
    u64 mmap_tag = pos;
    *(u32 *)(info + pos) = 6;
    *(u32 *)(info + pos + 8) = 24;   /* entry size */
    *(u32 *)(info + pos + 12) = 0;   /* entry version */
    pos += 16;
    for (u64 off = 0; off + desc_size <= mmap_size; off += desc_size) {
        u8 *d = mmap_buf + off;
        u32 type = rd32(d, 0);
        u64 base = rd64(d, 8);
        u64 pages = rd64(d, 24);
        u64 mb_type = (type == 7) ? 1 : 2; /* conventional -> usable */
        *(u64 *)(info + pos) = base;
        *(u64 *)(info + pos + 8) = pages * 4096;
        *(u32 *)(info + pos + 16) = (u32)mb_type;
        *(u32 *)(info + pos + 20) = 0;
        pos += 24;
    }
    *(u32 *)(info + mmap_tag + 4) = (u32)(pos - mmap_tag);
    /* end tag */
    *(u32 *)(info + pos) = 0;
    *(u32 *)(info + pos + 4) = 8;
    pos += 8;
    *(u32 *)info = (u32)pos;
    *(u32 *)(info + 4) = 0;
    /* ExitBootServices (retry with fresh map key) */
    for (int tries = 0; tries < 4; tries++) {
        u64 status = bs_fn(232)(image_handle, (void *)map_key, 0, 0, 0);
        if (status == 0) break;
        mmap_size = sizeof mmap_buf;
        bs_fn(56)(&mmap_size, mmap_buf, &map_key, &desc_size, &desc_ver);
    }
    /* Jump to kernel efi_entry: SysV RDI=magic, RSI=info */
    __asm__ volatile("cli\n"
                     "mov $0x36d76289, %%edi\n"
                     "mov %0, %%rsi\n"
                     "jmp *%1\n"
                     ::"r"(info_addr), "r"((u64)EFI_ENTRY_ADDR)
                     : "rdi", "rsi", "memory");
    for (;;) { __asm__ volatile("hlt"); }
    return 0;
}
