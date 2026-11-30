
#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>

/* Mo ket noi database */
sqlite3 *db_open(void);

/* Khoi tao cac bang */
int db_init(sqlite3 *db);

/* Dong ket noi */
void db_close(sqlite3 *db);

#endif
