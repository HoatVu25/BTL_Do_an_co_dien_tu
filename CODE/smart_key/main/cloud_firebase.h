#ifndef CLOUD_FIREBASE_H
#define CLOUD_FIREBASE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void cloud_firebase_start(void);
void cloud_firebase_mark_dirty(void);
void cloud_firebase_enqueue_log(const char *time_str, const char *method,
                                const char *user, bool valid);
void cloud_firebase_set_rfid_learned(const char *uid);
void cloud_firebase_set_enroll_status(const char *message, bool done, bool ok);
void cloud_firebase_request_clear_logs(void);

#ifdef __cplusplus
}
#endif

#endif /* CLOUD_FIREBASE_H */
