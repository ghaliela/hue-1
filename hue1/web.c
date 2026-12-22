/* HUE-1's own calls for its page (web/device.js), beside fm1-base's emu_web.c */
__attribute__((used, visibility("default"))) void web_goto(int lesson) { go_to = lesson; }
__attribute__((used, visibility("default"))) uint8_t *web_stars(void) { return sv.stars; }
__attribute__((used, visibility("default"))) int web_lesson(void) { return (int)ui.sel; }
__attribute__((used, visibility("default"))) int web_screen(void) { return ui.scr; }
__attribute__((used, visibility("default"))) uint8_t *web_book(void) { return sv.more; }   /* the songs' and mixes' stars, 96 */
