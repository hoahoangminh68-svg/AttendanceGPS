#ifndef ATTENDANCE_H
#define ATTENDANCE_H

#include <sqlite3.h>
#include "../third_party/mongoose.h"

void handle_gps_checkin(struct mg_connection *c,
                        struct mg_http_message *hm,
                        sqlite3 *db);

void handle_gps_checkout(struct mg_connection *c,
                         struct mg_http_message *hm,
                         sqlite3 *db);

void handle_get_my_attendance(struct mg_connection *c,
                              struct mg_http_message *hm,
                              sqlite3 *db);

void handle_get_session_attendance(struct mg_connection *c,
                                   struct mg_http_message *hm,
                                   sqlite3 *db);

void handle_get_attendance_statistics(struct mg_connection *c,
                                      struct mg_http_message *hm,
                                      sqlite3 *db);

#endif