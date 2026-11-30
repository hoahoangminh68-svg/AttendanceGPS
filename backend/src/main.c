
#include <stdio.h>
#include "../include/common.h"
#include "../include/database.h"
#include "../include/server.h"

int main(void) {
    printf("================================\n");
    printf("  ATTENDANCE SYSTEM - C BACKEND\n");
    printf("================================\n");

    // Mo ket noi SQLite
    sqlite3 *db = db_open();

    if (db == NULL) {
        printf("[ERROR] Cannot connect to database!\n");
        return 1;
    }

    // Khoi tao cac bang du lieu
    if (!db_init(db)) {
        printf("[ERROR] Cannot initialize database!\n");
        db_close(db);
        return 1;
    }

    printf("[SYSTEM] Backend initialized successfully!\n");

    // Khoi dong HTTP Server
    server_start(db);

    db_close(db);

    return 0;
}
