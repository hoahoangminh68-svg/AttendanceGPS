
#ifndef AUTH_H
#define AUTH_H

#include <sqlite3.h>
#include "../third_party/mongoose.h"

void handle_register(struct mg_connection *c,
                     struct mg_http_message *hm,
                     sqlite3 *db);

void handle_login(struct mg_connection *c,
                  struct mg_http_message *hm,
                  sqlite3 *db);
                  void handle_logout(struct mg_connection *c,
                   struct mg_http_message *hm,
                   sqlite3 *db);

int authenticate_user(struct mg_http_message *hm, sqlite3 *db);

int is_teacher(sqlite3 *db, int user_id);

#endif
