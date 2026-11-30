
#include <stdio.h>
#include <sqlite3.h>
#include <string.h>
#include "../include/database.h"
static int ensure_column(
    sqlite3 *db,
    const char *table,
    const char *column,
    const char *definition
) {
    char sql[256];
    sqlite3_stmt *stmt = NULL;
    int found = 0;

    snprintf(sql, sizeof(sql), "PRAGMA table_info(%s);", table);

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *name = sqlite3_column_text(stmt, 1);

        if (name && strcmp((const char *)name, column) == 0) {
            found = 1;
            break;
        }
    }

    sqlite3_finalize(stmt);

    if (found) {
        return 1;
    }

    snprintf(
        sql,
        sizeof(sql),
        "ALTER TABLE %s ADD COLUMN %s %s;",
        table,
        column,
        definition
    );

    char *error = NULL;
    int result = sqlite3_exec(db, sql, NULL, NULL, &error);

    if (result != SQLITE_OK) {
        printf("[DATABASE] Migration error: %s\n",
               error ? error : sqlite3_errmsg(db));
        sqlite3_free(error);
        return 0;
    }

    printf("[DATABASE] Added column %s.%s\n", table, column);
    return 1;
}

sqlite3 *db_open(void) {
    sqlite3 *db = NULL;

    int result = sqlite3_open(
        "database/attendance.db",
        &db
    );

    if (result != SQLITE_OK) {
        printf("[DATABASE] Cannot open database: %s\n",
               sqlite3_errmsg(db));

        sqlite3_close(db);
        return NULL;
    }

    sqlite3_exec(db, "PRAGMA foreign_keys = ON;",
                 NULL, NULL, NULL);

    printf("[DATABASE] Connection successful!\n");

    return db;
}

int db_init(sqlite3 *db) {
    const char *sql =
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "full_name TEXT NOT NULL,"
        "email TEXT NOT NULL UNIQUE,"
        "password_hash TEXT NOT NULL,"
        "role TEXT NOT NULL CHECK(role IN ('student','teacher'))"
        ");"

                "CREATE TABLE IF NOT EXISTS classes ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "class_name TEXT NOT NULL,"
        "subject_name TEXT NOT NULL,"
        "teacher_id INTEGER,"
        "FOREIGN KEY(teacher_id) REFERENCES users(id)"
        ");"

        "CREATE TABLE IF NOT EXISTS enrollments ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "user_id INTEGER NOT NULL,"
        "class_id INTEGER NOT NULL,"
        "FOREIGN KEY(user_id) REFERENCES users(id),"
        "FOREIGN KEY(class_id) REFERENCES classes(id),"
        "UNIQUE(user_id, class_id)"
        ");"

        "CREATE TABLE IF NOT EXISTS rooms ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "room_name TEXT NOT NULL,"
        "latitude REAL NOT NULL,"
        "longitude REAL NOT NULL,"
        "allowed_radius REAL NOT NULL DEFAULT 50"
        ");"

        "CREATE TABLE IF NOT EXISTS sessions ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "class_id INTEGER NOT NULL,"
        "room_id INTEGER NOT NULL,"
        "teacher_id INTEGER NOT NULL,"
        "start_time TEXT NOT NULL,"
        "end_time TEXT,"
        "status TEXT NOT NULL DEFAULT 'open',"
        "FOREIGN KEY(class_id) REFERENCES classes(id),"
        "FOREIGN KEY(room_id) REFERENCES rooms(id),"
        "FOREIGN KEY(teacher_id) REFERENCES users(id)"
        ");"

        "CREATE TABLE IF NOT EXISTS attendance ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "session_id INTEGER NOT NULL,"
        "student_id INTEGER NOT NULL,"
        "checkin_time TEXT NOT NULL,"
        "latitude REAL NOT NULL,"
        "longitude REAL NOT NULL,"
        "gps_accuracy REAL,"
        "distance REAL,"
               "status TEXT NOT NULL DEFAULT 'present',"
        "FOREIGN KEY(session_id) REFERENCES sessions(id),"
        "FOREIGN KEY(student_id) REFERENCES users(id),"
        "UNIQUE(session_id, student_id)"
        ");"

        "CREATE TABLE IF NOT EXISTS auth_sessions ("
        "token_hash TEXT PRIMARY KEY,"
        "user_id INTEGER NOT NULL,"
        "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "expires_at TEXT NOT NULL,"
        "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
        ");";
    char *error_message = NULL;

    int result = sqlite3_exec(
        db,
        sql,
        NULL,
        NULL,
        &error_message
    );

    if (result != SQLITE_OK) {
        printf("[DATABASE] Initialization failed: %s\n",
               error_message);

        sqlite3_free(error_message);
        return 0;
    }

    
    // Check whether student_code column already exists
    sqlite3_stmt *stmt = NULL;
    int has_student_code = 0;

    result = sqlite3_prepare_v2(
        db,
        "PRAGMA table_info(users);",
        -1,
        &stmt,
        NULL
    );

    if (result != SQLITE_OK) {
        printf("[DATABASE] Cannot inspect users table: %s\n",
               sqlite3_errmsg(db));
        return 0;
    }

    while ((result = sqlite3_step(stmt)) == SQLITE_ROW) {
        const unsigned char *column_name =
            sqlite3_column_text(stmt, 1);

        if (column_name != NULL &&
            strcmp((const char *)column_name, "student_code") == 0) {
            has_student_code = 1;
            break;
        }
    }

    sqlite3_finalize(stmt);

    if (result != SQLITE_ROW && result != SQLITE_DONE) {
        printf("[DATABASE] Cannot inspect table columns: %s\n",
               sqlite3_errmsg(db));
        return 0;
    }

    // Add student_code if it does not exist
    if (!has_student_code) {
        result = sqlite3_exec(
            db,
            "ALTER TABLE users ADD COLUMN student_code TEXT;",
            NULL,
            NULL,
            &error_message
        );

        if (result != SQLITE_OK) {
            printf("[DATABASE] Cannot add student_code: %s\n",
                   error_message);
            sqlite3_free(error_message);
            return 0;
        }

        printf("[DATABASE] Added student_code column.\n");
    }

    // Ensure student codes are unique
    result = sqlite3_exec(
        db,
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_users_student_code "
        "ON users(student_code) "
        "WHERE student_code IS NOT NULL AND student_code <> '';",
        NULL,
        NULL,
        &error_message
    );

    if (result != SQLITE_OK) {
        printf("[DATABASE] Cannot create student_code index: %s\n",
               error_message);
        sqlite3_free(error_message);
        return 0;
    }

        // Check whether teacher_id column already exists
    sqlite3_stmt *class_stmt = NULL;
    int has_teacher_id = 0;

    result = sqlite3_prepare_v2(
        db,
        "PRAGMA table_info(classes);",
        -1,
        &class_stmt,
        NULL
    );

    if (result != SQLITE_OK) {
        printf("[DATABASE] Cannot inspect classes table: %s\n",
               sqlite3_errmsg(db));
        return 0;
    }

    while ((result = sqlite3_step(class_stmt)) == SQLITE_ROW) {
        const unsigned char *column_name =
            sqlite3_column_text(class_stmt, 1);

        if (column_name != NULL &&
            strcmp((const char *)column_name, "teacher_id") == 0) {
            has_teacher_id = 1;
            break;
        }
    }

    sqlite3_finalize(class_stmt);

    if (result != SQLITE_ROW && result != SQLITE_DONE) {
        printf("[DATABASE] Cannot inspect classes columns: %s\n",
               sqlite3_errmsg(db));
        return 0;
    }

    // Add teacher_id if it does not exist
    if (!has_teacher_id) {
        result = sqlite3_exec(
            db,
            "ALTER TABLE classes ADD COLUMN teacher_id INTEGER "
            "REFERENCES users(id);",
            NULL,
            NULL,
            &error_message
        );

        if (result != SQLITE_OK) {
            printf("[DATABASE] Cannot add teacher_id: %s\n",
                   error_message);
            sqlite3_free(error_message);
            return 0;
        }

        printf("[DATABASE] Added teacher_id column.\n");
    }
       // ==========================================
    // ATTENDGPS MIGRATION
    // ==========================================

    // 1. Scheduled session fields
    if (!ensure_column(db, "sessions", "scheduled_start", "TEXT") ||
        !ensure_column(db, "sessions", "checkin_deadline", "TEXT") ||
        !ensure_column(db, "sessions", "scheduled_end", "TEXT") ||
        !ensure_column(db, "sessions", "recheck_enabled",
                       "INTEGER NOT NULL DEFAULT 1") ||
        !ensure_column(db, "sessions", "recheck_interval_min",
                       "INTEGER NOT NULL DEFAULT 20") ||
        !ensure_column(db, "sessions", "recheck_interval_max",
                       "INTEGER NOT NULL DEFAULT 35") ||
        !ensure_column(db, "sessions", "recheck_grace_seconds",
                       "INTEGER NOT NULL DEFAULT 180")) {
        return 0;
    }

    // 2. Checkout GPS fields
    if (!ensure_column(db, "attendance", "checkout_time", "TEXT") ||
        !ensure_column(db, "attendance", "checkout_latitude", "REAL") ||
        !ensure_column(db, "attendance", "checkout_longitude", "REAL") ||
        !ensure_column(db, "attendance", "checkout_gps_accuracy", "REAL") ||
        !ensure_column(db, "attendance", "checkout_distance", "REAL")) {
        return 0;
    }

    // 3. Absence records
    const char *migration_sql =
        "CREATE TABLE IF NOT EXISTS session_absences ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "session_id INTEGER NOT NULL,"
        "student_id INTEGER NOT NULL,"
        "marked_at TEXT NOT NULL,"
        "status TEXT NOT NULL DEFAULT 'absent',"
        "FOREIGN KEY(session_id) REFERENCES sessions(id),"
        "FOREIGN KEY(student_id) REFERENCES users(id),"
        "UNIQUE(session_id, student_id)"
        ");"

        // 4. GPS recheck challenges
        "CREATE TABLE IF NOT EXISTS attendance_rechecks ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "session_id INTEGER NOT NULL,"
        "student_id INTEGER NOT NULL,"
        "challenge_at TEXT NOT NULL,"
        "deadline_at TEXT NOT NULL,"
        "checked_at TEXT,"
        "latitude REAL,"
        "longitude REAL,"
        "gps_accuracy REAL,"
        "distance REAL,"
        "status TEXT NOT NULL DEFAULT 'pending',"
        "FOREIGN KEY(session_id) REFERENCES sessions(id),"
        "FOREIGN KEY(student_id) REFERENCES users(id)"
        ");"

        "CREATE INDEX IF NOT EXISTS idx_rechecks_pending "
        "ON attendance_rechecks(status, deadline_at);"

        "CREATE INDEX IF NOT EXISTS idx_absences_session "
        "ON session_absences(session_id);";

    char *migration_error = NULL;

    result = sqlite3_exec(
        db,
        migration_sql,
        NULL,
        NULL,
        &migration_error
    );

    if (result != SQLITE_OK) {
        printf("[DATABASE] Migration failed: %s\n",
               migration_error ? migration_error : sqlite3_errmsg(db));
        sqlite3_free(migration_error);
        return 0;
    }

    printf("[DATABASE] AttendGPS migration completed!\n");
    printf("[DATABASE] Tables initialized successfully!\n");

    return 1;
}

void db_close(sqlite3 *db) {
    if (db != NULL) {
        sqlite3_close(db);
        printf("[DATABASE] Connection closed.\n");
    }
}
