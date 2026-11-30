#ifndef SESSIONS_H
#define SESSIONS_H

#include <sqlite3.h>
#include "../third_party/mongoose.h"

void handle_create_session(struct mg_connection *c,
                           struct mg_http_message *hm,
                           sqlite3 *db);
void handle_get_sessions(struct mg_connection *c,
                         struct mg_http_message *hm,
                         sqlite3 *db);
void handle_get_student_sessions(struct mg_connection *c,
                                 struct mg_http_message *hm,
                                 sqlite3 *db);

void handle_close_session(struct mg_connection *c,
                          struct mg_http_message *hm,
                          sqlite3 *db);
void process_scheduled_sessions(sqlite3 *db);
void process_attendance_deadlines(sqlite3 *db);
void process_session_closures(sqlite3 *db);

#endif