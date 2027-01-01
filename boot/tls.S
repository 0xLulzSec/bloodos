/* TLS cells (__blood_export_jmp, __blood_rt_tls) are defined by the Blood
 * runtime object itself; the linker script collects .tbss.* and the boot
 * stub points FS base at __tbss_end (variant-II local-exec model). */
.section .text
