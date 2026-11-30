#ifndef ROOMS_H
#define ROOMS_H

#include <sqlite3.h>
#include "../third_party/mongoose.h"

void handle_create_room(struct mg_connection *c,
                        struct mg_http_message *hm,
                        sqlite3 *db);

void handle_update_room(struct mg_connection *c,
                        struct mg_http_message *hm,
                        sqlite3 *db);

void handle_delete_room(struct mg_connection *c,
                        struct mg_http_message *hm,
                        sqlite3 *db);

void handle_get_rooms(struct mg_connection *c,
                      struct mg_http_message *hm,
                      sqlite3 *db);

#endif