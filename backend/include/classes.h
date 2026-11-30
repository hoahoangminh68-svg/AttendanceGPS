#ifndef CLASSES_H
#define CLASSES_H

#include <sqlite3.h>
#include "../third_party/mongoose.h"

void handle_create_class(struct mg_connection *c,
                         struct mg_http_message *hm,
                         sqlite3 *db);

void handle_get_classes(struct mg_connection *c,
                        struct mg_http_message *hm,
                        sqlite3 *db);

void handle_enroll_student(struct mg_connection *c,
                           struct mg_http_message *hm,
                           sqlite3 *db);

void handle_get_class_students(struct mg_connection *c,
                               struct mg_http_message *hm,
                               sqlite3 *db);

#endif