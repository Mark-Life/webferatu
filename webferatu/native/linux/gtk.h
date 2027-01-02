// The parts of GTK 3 and WebKitGTK 4.1 that the helper calls, in our own words. Both are loaded when the helper starts:
// no header and no library of them is needed to build an app, and one without them still runs.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct Object Object;
typedef struct Error { uint32_t domain; int code; char *message; } Error;
typedef struct { double r, g, b, a; } Rgba;
typedef struct { int x, y, w, h; } Box;
typedef void (*Hook)(void);
typedef struct { unsigned long type; const char *name; unsigned class_size, instance_size; } TypeQuery;

// As the two libraries lay them out, which they keep for all of GTK 3.
typedef struct { int type; Object *window; int8_t sent; uint32_t time; double x, y; double *axes; uint32_t state, button; Object *device; double x_root, y_root; } Button;
typedef struct { int type; Object *window; int8_t sent; uint32_t time; double x, y; double *axes; uint32_t state; int16_t hint; Object *device; double x_root, y_root; } Motion;
typedef struct { int type; Object *window; int8_t sent; uint32_t time; double x, y; uint32_t state; int direction; Object *device; double x_root, y_root, dx, dy; uint32_t stop : 1; } Scroll;
typedef struct { int type; Object *window; int8_t sent; uint32_t time, state, keyval; int length; char *string; uint16_t keycode; uint8_t group; uint32_t modifier : 1; } Key;
typedef struct { int type; Object *window; int8_t sent; Object *subwindow; uint32_t time; double x, y, x_root, y_root; int mode, detail, focus; uint32_t state; } Crossing;
typedef struct { int type; Object *window; int8_t sent; int16_t in; } Focus;
typedef struct { uint32_t keycode; int group, level; } KeymapKey;
enum { EV_MOTION = 3, EV_PRESS = 4, EV_RELEASE = 7, EV_KEY_DOWN = 8, EV_KEY_UP = 9, EV_ENTER = 10, EV_LEAVE = 11, EV_FOCUS = 12, EV_SCROLL = 31, SMOOTH = 4 };
enum { SHIFT = 1 << 0, CONTROL = 1 << 2, ALT = 1 << 3, SUPER = 1 << 26, BUTTON_1 = 1 << 8 };

#define WF_CALLS(F) \
    F(int, gtk_init_check, (int *, char ***)) F(void, gtk_main, (void)) \
    F(unsigned long, gtk_window_get_type, (void)) F(unsigned long, gtk_offscreen_window_get_type, (void)) F(void, g_type_query, (unsigned long, TypeQuery *)) F(unsigned long, g_type_register_static_simple, (unsigned long, const char *, unsigned, void (*)(void *, void *), unsigned, void *, int)) F(Object *, gtk_settings_get_default, (void)) \
    F(Object *, gtk_box_new, (int, int)) F(Object *, gtk_drawing_area_new, (void)) F(void, gtk_box_pack_start, (Object *, Object *, int, int, unsigned)) \
    F(void, gtk_container_add, (Object *, Object *)) F(void, gtk_widget_show_all, (Object *)) F(void, gtk_widget_show, (Object *)) F(void, gtk_widget_hide, (Object *)) F(void, gtk_widget_destroy, (Object *)) \
    F(void, gtk_widget_set_size_request, (Object *, int, int)) F(void, gtk_widget_set_can_focus, (Object *, int)) F(void, gtk_widget_grab_focus, (Object *)) F(void, gtk_widget_queue_draw, (Object *)) \
    F(void, gtk_window_resize, (Object *, int, int)) \
    F(void, gtk_widget_draw, (Object *, void *)) F(int, gtk_widget_event, (Object *, void *)) F(Object *, gtk_widget_get_window, (Object *)) F(int, gtk_widget_get_scale_factor, (Object *)) \
    F(Object *, gtk_clipboard_get, (void *)) F(void, gtk_clipboard_request_text, (Object *, void (*)(Object *, const char *, void *), void *)) \
    F(void *, gdk_event_new, (int)) F(void, gdk_event_free, (void *)) F(void, gdk_event_set_device, (void *, Object *)) \
    F(Object *, gdk_display_get_default, (void)) F(const char *, g_type_name_from_instance, (Object *)) F(Object *, gdk_display_get_default_seat, (Object *)) F(Object *, gdk_seat_get_pointer, (Object *)) F(Object *, gdk_seat_get_keyboard, (Object *)) \
    F(uint32_t, gdk_unicode_to_keyval, (uint32_t)) F(Object *, gdk_keymap_get_for_display, (Object *)) F(int, gdk_keymap_get_entries_for_keyval, (Object *, uint32_t, KeymapKey **, int *)) \
    F(int, gdk_cairo_get_clip_rectangle, (void *, Box *)) F(void, gdk_error_trap_push, (void)) \
    F(void *, cairo_image_surface_create, (int, int, int)) F(void, cairo_surface_destroy, (void *)) F(void, cairo_surface_flush, (void *)) F(void, cairo_surface_set_device_scale, (void *, double, double)) \
    F(uint8_t *, cairo_image_surface_get_data, (void *)) F(int, cairo_image_surface_get_stride, (void *)) F(int, cairo_surface_status, (void *)) \
    F(int, cairo_surface_write_to_png_stream, (void *, int (*)(void *, const uint8_t *, unsigned), void *)) F(void *, cairo_create, (void *)) F(void, cairo_destroy, (void *)) F(void, cairo_set_operator, (void *, int)) F(void, cairo_set_source_rgba, (void *, double, double, double, double)) \
    F(void, cairo_rectangle, (void *, double, double, double, double)) F(void, cairo_clip, (void *)) F(void, cairo_paint, (void *)) F(void, cairo_fill, (void *)) F(void, cairo_fill_preserve, (void *)) F(void, cairo_stroke, (void *)) \
    F(void, cairo_line_to, (void *, double, double)) F(void, cairo_close_path, (void *)) F(void, cairo_set_line_width, (void *, double)) F(void, cairo_surface_mark_dirty, (void *)) \
    F(void *, g_type_class_ref, (unsigned long)) F(Object *, g_object_ref_sink, (Object *)) F(Object *, g_object_ref, (Object *)) F(void, g_object_unref, (Object *)) F(void, g_object_set, (Object *, const char *, ...)) \
    F(unsigned long, g_signal_connect_data, (Object *, const char *, Hook, void *, Hook, int)) F(unsigned, g_signal_handlers_disconnect_matched, (Object *, int, unsigned, uint32_t, void *, void *, void *)) \
    F(unsigned, g_timeout_add, (unsigned, int (*)(void *), void *)) F(unsigned, g_timeout_add_full, (int, unsigned, int (*)(void *), void *, void *)) F(unsigned, g_unix_fd_add, (int, int, int (*)(int, int, void *), void *)) F(int, g_source_remove, (unsigned)) \
    F(void *, g_bytes_new, (const void *, size_t)) F(void, g_bytes_unref, (void *)) F(const void *, g_bytes_get_data, (void *, size_t *)) F(void, g_free, (void *)) F(void, g_error_free, (Error *)) F(const char *, g_get_user_cache_dir, (void)) F(const char *, g_get_user_runtime_dir, (void)) \
    F(void *, g_variant_new_parsed, (const char *, ...)) \
    F(Object *, webkit_web_context_new_with_website_data_manager, (Object *)) F(unsigned long, webkit_website_data_manager_get_type, (void)) F(void, webkit_web_context_set_sandbox_enabled, (Object *, int)) F(void, webkit_web_context_set_cache_model, (Object *, int)) F(Object *, webkit_web_view_get_website_data_manager, (Object *)) \
    F(void, webkit_website_data_manager_set_network_proxy_settings, (Object *, int, void *)) F(void *, webkit_network_proxy_settings_new, (const char *, const char *const *)) F(void, webkit_network_proxy_settings_free, (void *)) \
    F(unsigned long, webkit_web_view_get_type, (void)) F(Object *, g_object_new, (unsigned long, const char *, ...)) \
    F(Object *, webkit_settings_new, (void)) F(void *, webkit_settings_get_all_features, (void)) F(size_t, webkit_feature_list_get_length, (void *)) F(void *, webkit_feature_list_get, (void *, size_t)) F(void, webkit_feature_list_unref, (void *)) \
    F(const char *, webkit_feature_get_identifier, (void *)) F(void, webkit_settings_set_feature_enabled, (Object *, void *, int)) \
    F(Object *, webkit_user_content_manager_new, (void)) F(void, webkit_user_content_manager_add_script, (Object *, void *)) F(void, webkit_user_content_manager_add_filter, (Object *, void *)) \
    F(int, webkit_user_content_manager_register_script_message_handler, (Object *, const char *)) F(int, webkit_user_content_manager_register_script_message_handler_in_world, (Object *, const char *, const char *)) \
    F(void *, webkit_user_script_new, (const char *, int, int, const char *const *, const char *const *)) F(void *, webkit_user_script_new_for_world, (const char *, int, int, const char *, const char *const *, const char *const *)) F(void, webkit_user_script_unref, (void *)) \
    F(Object *, webkit_user_content_filter_store_new, (const char *)) \
    F(void, webkit_user_content_filter_store_save, (Object *, const char *, void *, Object *, void (*)(Object *, Object *, void *), void *)) F(void *, webkit_user_content_filter_store_save_finish, (Object *, Object *, Error **)) \
    F(Object *, webkit_javascript_result_get_js_value, (void *)) \
    F(void, webkit_web_view_load_html, (Object *, const char *, const char *)) F(void, webkit_web_view_stop_loading, (Object *)) F(const char *, webkit_web_view_get_uri, (Object *)) F(void, webkit_web_view_set_background_color, (Object *, const Rgba *)) F(void, webkit_web_view_set_zoom_level, (Object *, double)) \
    F(void, webkit_web_view_terminate_web_process, (Object *)) F(void, webkit_web_view_execute_editing_command_with_argument, (Object *, const char *, const char *)) \
    F(void, webkit_web_view_call_async_javascript_function, (Object *, const char *, ptrdiff_t, void *, const char *, const char *, Object *, void (*)(Object *, Object *, void *), void *)) F(Object *, webkit_web_view_call_async_javascript_function_finish, (Object *, Object *, Error **)) \
    F(Object *, webkit_navigation_policy_decision_get_navigation_action, (Object *)) F(int, webkit_navigation_action_get_navigation_type, (Object *)) F(Object *, webkit_navigation_action_get_request, (Object *)) F(int, webkit_navigation_action_is_user_gesture, (Object *)) \
    F(const char *, webkit_uri_request_get_uri, (Object *)) F(const char *, webkit_uri_request_get_http_method, (Object *)) F(int, webkit_response_policy_decision_is_main_frame_main_resource, (Object *)) F(int, webkit_response_policy_decision_is_mime_type_supported, (Object *)) \
    F(void, webkit_policy_decision_ignore, (Object *)) F(void, webkit_policy_decision_use, (Object *)) F(void, webkit_permission_request_deny, (Object *)) F(void, webkit_file_chooser_request_cancel, (Object *)) F(void, webkit_authentication_request_cancel, (Object *)) F(void, webkit_color_chooser_request_cancel, (Object *)) F(void, webkit_download_cancel, (Object *)) F(Object *, webkit_download_get_web_view, (Object *)) \
    F(const char *, g_quark_to_string, (uint32_t)) F(int, g_type_check_instance_is_a, (Object *, unsigned long)) F(const char *, g_get_user_data_dir, (void)) F(char *, g_compute_checksum_for_string, (int, const char *, ptrdiff_t)) F(char *, g_filename_to_uri, (const char *, const char *, Error **)) F(const char *, soup_message_headers_get_one, (void *, const char *)) \
    F(unsigned long, webkit_web_context_get_type, (void)) F(Object *, webkit_web_context_new_ephemeral, (void)) F(Object *, webkit_web_context_get_website_data_manager, (Object *)) F(Object *, webkit_web_context_get_cookie_manager, (Object *)) F(void, webkit_web_context_allow_tls_certificate_for_host, (Object *, Object *, const char *)) \
    F(void, webkit_cookie_manager_set_persistent_storage, (Object *, const char *, int)) F(void, webkit_website_data_manager_set_itp_enabled, (Object *, int)) F(void, webkit_website_data_manager_set_persistent_credential_storage_enabled, (Object *, int)) F(void, webkit_website_data_manager_clear, (Object *, int, int64_t, Object *, void *, void *)) \
    F(const char *, webkit_settings_get_user_agent, (Object *)) F(void, webkit_web_view_load_uri, (Object *, const char *)) F(void, webkit_web_view_reload, (Object *)) F(void, webkit_web_view_go_back, (Object *)) F(void, webkit_web_view_go_forward, (Object *)) F(int, webkit_web_view_can_go_back, (Object *)) F(int, webkit_web_view_can_go_forward, (Object *)) \
    F(int, webkit_web_view_is_loading, (Object *)) F(const char *, webkit_web_view_get_title, (Object *)) F(Object *, webkit_web_view_get_back_forward_list, (Object *)) F(void *, webkit_back_forward_list_get_current_item, (Object *)) F(const char *, webkit_back_forward_list_item_get_uri, (void *)) F(void, webkit_web_view_go_to_back_forward_list_item, (Object *, void *)) \
    F(void *, webkit_web_view_get_session_state, (Object *)) F(void, webkit_web_view_restore_session_state, (Object *, void *)) F(void, webkit_web_view_session_state_unref, (void *)) \
    F(void *, webkit_script_dialog_ref, (void *)) F(void, webkit_script_dialog_unref, (void *)) F(void, webkit_script_dialog_close, (void *)) F(int, webkit_script_dialog_get_dialog_type, (void *)) F(const char *, webkit_script_dialog_get_message, (void *)) F(void, webkit_script_dialog_confirm_set_confirmed, (void *, int)) \
    F(const char *, webkit_script_dialog_prompt_get_default_text, (void *)) F(void, webkit_script_dialog_prompt_set_text, (void *, const char *)) F(int, webkit_file_chooser_request_get_select_multiple, (Object *)) F(void, webkit_file_chooser_request_select_files, (Object *, const char *const *)) \
    F(void, webkit_authentication_request_authenticate, (Object *, void *)) F(const char *, webkit_authentication_request_get_host, (Object *)) F(unsigned, webkit_authentication_request_get_port, (Object *)) F(const char *, webkit_authentication_request_get_realm, (Object *)) F(int, webkit_authentication_request_get_scheme, (Object *)) F(int, webkit_authentication_request_is_retry, (Object *)) \
    F(void *, webkit_authentication_request_get_security_origin, (Object *)) F(const char *, webkit_security_origin_get_protocol, (void *)) F(void, webkit_security_origin_unref, (void *)) F(void *, webkit_credential_new, (const char *, const char *, int)) F(void, webkit_credential_free, (void *)) \
    F(void, webkit_permission_request_allow, (Object *)) F(unsigned long, webkit_user_media_permission_request_get_type, (void)) F(unsigned long, webkit_geolocation_permission_request_get_type, (void)) F(int, webkit_user_media_permission_is_for_audio_device, (Object *)) F(int, webkit_user_media_permission_is_for_video_device, (Object *)) F(int, webkit_user_media_permission_is_for_display_device, (Object *)) \
    F(void, webkit_policy_decision_download, (Object *)) F(Object *, webkit_response_policy_decision_get_response, (Object *)) F(void *, webkit_uri_response_get_http_headers, (Object *)) F(uint64_t, webkit_uri_response_get_content_length, (Object *)) F(const char *, webkit_uri_response_get_uri, (Object *)) \
    F(Object *, webkit_download_get_response, (Object *)) F(void, webkit_download_set_destination, (Object *, const char *)) F(uint64_t, webkit_download_get_received_data_length, (Object *)) \
    F(unsigned, webkit_option_menu_get_n_items, (Object *)) F(void *, webkit_option_menu_get_item, (Object *, unsigned)) F(void, webkit_option_menu_activate_item, (Object *, unsigned)) F(void, webkit_option_menu_close, (Object *)) \
    F(const char *, webkit_option_menu_item_get_label, (void *)) F(int, webkit_option_menu_item_is_enabled, (void *)) F(int, webkit_option_menu_item_is_group_label, (void *)) F(int, webkit_option_menu_item_is_selected, (void *)) \
    F(Object *, webkit_web_resource_get_response, (Object *)) F(unsigned, webkit_uri_response_get_status_code, (Object *)) \
    F(char *, jsc_value_to_string, (Object *)) F(void *, jsc_value_to_string_as_bytes, (Object *)) F(char *, jsc_value_to_json, (Object *, unsigned)) F(int, jsc_value_is_undefined, (Object *)) F(int, jsc_value_is_number, (Object *)) F(double, jsc_value_to_double, (Object *)) F(Object *, jsc_value_new_string, (Object *, const char *)) \
    F(Object *, jsc_context_new, (void)) F(Object *, jsc_context_evaluate, (Object *, const char *, ptrdiff_t)) F(void, jsc_context_set_value, (Object *, const char *, Object *)) F(Object *, jsc_context_get_exception, (Object *)) F(const char *, jsc_exception_get_message, (Object *)) \
    F(Object *, jsc_value_new_function_variadic, (Object *, const char *, Hook, void *, Hook, unsigned long)) F(Object *, jsc_value_function_call, (Object *, unsigned long, ...)) \
    F(int, webkit_user_content_manager_register_script_message_handler_with_reply, (Object *, const char *, const char *)) F(void *, webkit_script_message_reply_ref, (void *)) F(void, webkit_script_message_reply_unref, (void *)) F(void, webkit_script_message_reply_return_value, (void *, Object *)) \
    F(Object *, webkit_web_view_get_find_controller, (Object *)) F(void, webkit_find_controller_search, (Object *, const char *, uint32_t, unsigned)) F(void, webkit_find_controller_search_finish, (Object *))

// Hidden: else the libraries would find these in place of their own functions.
#define WF_DECLARE(R, name, args) extern __attribute__((visibility("hidden"))) R (*name) args;
WF_CALLS(WF_DECLARE)

// Gives what is missing, or nothing.
const char *wf_load(void);
#define ON(object, signal, f, data) g_signal_connect_data(object, signal, (Hook)(f), data, NULL, 0)
