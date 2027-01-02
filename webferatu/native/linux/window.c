// The window around a page. Its picture is only in memory, as that of a `GtkOffscreenWindow`.
#include "helper.h"
#include <string.h>

// From these on a class has the methods of a widget.
enum { WIDGET_METHODS = 136 };

static void begins(void *class, void *data) {
    (void)data;
    uint8_t *to = class;
    const uint8_t *from = g_type_class_ref(gtk_offscreen_window_get_type()), *plain = g_type_class_ref(gtk_window_get_type());
    TypeQuery q;
    g_type_query(gtk_window_get_type(), &q);
    for (unsigned i = WIDGET_METHODS; i < q.class_size; i += sizeof(Hook)) if (memcmp(from + i, plain + i, sizeof(Hook))) memcpy(to + i, from + i, sizeof(Hook));
}

// For WebKit a page in a `GtkOffscreenWindow` itself is in no window: then no video and no sound ever loads, and no camera starts.
Object *wf_new_window(void) {
    static unsigned long type;
    TypeQuery q;
    if (!type) { g_type_query(gtk_window_get_type(), &q); type = g_type_register_static_simple(gtk_window_get_type(), "WebferatuWindow", q.class_size, begins, q.instance_size, NULL, 0); }
    return g_object_new(type, NULL);
}
