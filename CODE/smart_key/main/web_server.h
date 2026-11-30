#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void wifi_and_webserver_start(void);
void wifi_apply_new_credentials(void);
void web_handle_command_json(const char *payload);

void web_broadcast_full_state(void);
void web_broadcast_lcd(const char *line1, const char *line2);
void web_broadcast_access_event(const char *method, const char *user, bool valid,
                                const char *lcd1, const char *lcd2, const char *time_str);
void web_broadcast_rfid_learned(const char *uid);
void web_broadcast_fp_enroll_status(const char *message, bool done, bool ok);

#ifdef __cplusplus
}
#endif

#endif /* WEB_SERVER_H */
