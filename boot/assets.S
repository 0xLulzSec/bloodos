.section .rodata
.global wallpaper_raw
.global icons_raw
.global login_raw
.global desktop_raw
.global files_raw
.global clean_raw
wallpaper_raw:
.incbin "boot/wallpaper.raw"
icons_raw:
.incbin "boot/icons.raw"
login_raw:
.incbin "boot/login.raw"
desktop_raw:
.incbin "boot/desktop.raw"
files_raw:
.incbin "boot/files.raw"
clean_raw:
.incbin "boot/clean.raw"
