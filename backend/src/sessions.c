#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>

#include "../include/sessions.h"
#include "../include/auth.h"
void handle_create_session(struct mg_connection *c,
                                  struct mg_http_message *hm,
                                  sqlite3 *db) {
    // Xac thuc giang vien
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    if (!is_teacher(db, user_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Teacher permission required\"}\n");
        return;
    }

    if (hm->body.len > 4096) {
        mg_http_reply(c, 413,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Request body too large\"}\n");
        return;
    }

    // Doc class_id va room_id
    double class_id_value = 0;
    double room_id_value = 0;

    if (!mg_json_get_num(hm->body, "$.class_id", &class_id_value) ||
        !mg_json_get_num(hm->body, "$.room_id", &room_id_value) ||
        class_id_value <= 0 || room_id_value <= 0 ||
        class_id_value != (sqlite3_int64) class_id_value ||
        room_id_value != (sqlite3_int64) room_id_value) {

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid class_id or room_id\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    // Kiem tra lop hoc thuoc giang vien
    int result = sqlite3_prepare_v2(
        db,
        "SELECT 1 FROM classes WHERE id = ? AND teacher_id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int64(stmt, 1, (sqlite3_int64) class_id_value);
    sqlite3_bind_int(stmt, 2, user_id);

    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    stmt = NULL;

    if (result == SQLITE_DONE) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Class not found or not assigned to teacher\"}\n");
        return;
    }

    if (result != SQLITE_ROW) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    // Kiem tra phong hoc
    result = sqlite3_prepare_v2(
        db,
        "SELECT 1 FROM rooms WHERE id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int64(stmt, 1, (sqlite3_int64) room_id_value);

    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    stmt = NULL;

    if (result == SQLITE_DONE) {
        mg_http_reply(c, 404,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Room not found\"}\n");
        return;
    }

    if (result != SQLITE_ROW) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

        // Doc cac moc thoi gian (neu co)
    char *scheduled_start = mg_json_get_str(
        hm->body, "$.scheduled_start"
    );

    char *checkin_deadline = mg_json_get_str(
        hm->body, "$.checkin_deadline"
    );

    char *scheduled_end = mg_json_get_str(
        hm->body, "$.scheduled_end"
    );

    int has_start = scheduled_start != NULL &&
                    scheduled_start[0] != '\0';

    int has_deadline = checkin_deadline != NULL &&
                       checkin_deadline[0] != '\0';

    int has_end = scheduled_end != NULL &&
                  scheduled_end[0] != '\0';

    // Neu co len lich thi phai co du ca 3 moc
    if ((has_start || has_deadline || has_end) &&
        !(has_start && has_deadline && has_end)) {

        mg_free(scheduled_start);
        mg_free(checkin_deadline);
        mg_free(scheduled_end);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Please provide all three schedule times\"}\n");
        return;
    }

    int scheduled_mode = has_start && has_deadline && has_end;

    // Kiem tra thu tu thoi gian bang SQLite
    if (scheduled_mode) {
        result = sqlite3_prepare_v2(
            db,
            "SELECT CASE "
            "WHEN datetime(?1) IS NOT NULL "
            "AND datetime(?2) IS NOT NULL "
            "AND datetime(?3) IS NOT NULL "
            "AND datetime(?1) > datetime('now','localtime') "
            "AND datetime(?1) < datetime(?2) "
            "AND datetime(?2) <= datetime(?3) "
            "THEN 1 ELSE 0 END;",
            -1,
            &stmt,
            NULL
        );

        if (result != SQLITE_OK) {
            mg_free(scheduled_start);
            mg_free(checkin_deadline);
            mg_free(scheduled_end);

            mg_http_reply(c, 500,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Cannot validate schedule\"}\n");
            return;
        }

        sqlite3_bind_text(stmt, 1, scheduled_start, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, checkin_deadline, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, scheduled_end, -1, SQLITE_TRANSIENT);

        result = sqlite3_step(stmt);

        int valid_schedule =
            result == SQLITE_ROW && sqlite3_column_int(stmt, 0) == 1;

        sqlite3_finalize(stmt);
        stmt = NULL;

        if (!valid_schedule) {
            mg_free(scheduled_start);
            mg_free(checkin_deadline);
            mg_free(scheduled_end);

            mg_http_reply(c, 400,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Invalid schedule. Require start < deadline <= end and start in the future\"}\n");
            return;
        }
    }

    // Tao buoi hoc
    if (scheduled_mode) {
        result = sqlite3_prepare_v2(
            db,
            "INSERT INTO sessions "
            "(class_id, room_id, teacher_id, start_time, status, "
            "scheduled_start, checkin_deadline, scheduled_end) "
            "VALUES (?, ?, ?, datetime('now','localtime'), "
            "'scheduled', ?, ?, ?);",
            -1,
            &stmt,
            NULL
        );

        if (result == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, (sqlite3_int64) class_id_value);
            sqlite3_bind_int64(stmt, 2, (sqlite3_int64) room_id_value);
            sqlite3_bind_int(stmt, 3, user_id);

            sqlite3_bind_text(
                stmt, 4, scheduled_start, -1, SQLITE_TRANSIENT
            );

            sqlite3_bind_text(
                stmt, 5, checkin_deadline, -1, SQLITE_TRANSIENT
            );

            sqlite3_bind_text(
                stmt, 6, scheduled_end, -1, SQLITE_TRANSIENT
            );

            result = sqlite3_step(stmt);
        }
    } else {
        // Che do cu: mo buoi hoc ngay
        result = sqlite3_prepare_v2(
            db,
            "INSERT INTO sessions "
            "(class_id, room_id, teacher_id, start_time, status) "
            "VALUES (?, ?, ?, datetime('now','localtime'), 'open');",
            -1,
            &stmt,
            NULL
        );

        if (result == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, (sqlite3_int64) class_id_value);
            sqlite3_bind_int64(stmt, 2, (sqlite3_int64) room_id_value);
            sqlite3_bind_int(stmt, 3, user_id);

            result = sqlite3_step(stmt);
        }
    }

    mg_free(scheduled_start);
    mg_free(checkin_deadline);
    mg_free(scheduled_end);

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
    }

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot create session\"}\n");
        return;
    }

    sqlite3_int64 session_id = sqlite3_last_insert_rowid(db);

    mg_http_reply(c, 201,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\","
        "\"session_id\":%lld,"
        "\"session_status\":\"%s\","
        "\"message\":\"Session created successfully\"}\n",
        (long long) session_id,
        scheduled_mode ? "scheduled" : "open");
    }
// API: GET /api/sessions
void handle_get_sessions(struct mg_connection *c,
                                struct mg_http_message *hm,
                                sqlite3 *db) {
    int teacher_id = authenticate_user(hm, db);

    if (teacher_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    if (!is_teacher(db, teacher_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Teacher access required\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    const char *sql =
        "SELECT json_group_array(json_object("
        "'id', s.id, "
        "'class_id', s.class_id, "
        "'class_name', c.class_name, "
        "'subject_name', c.subject_name, "
        "'room_id', s.room_id, "
        "'room_name', r.room_name, "
                "'start_time', s.start_time, "
        "'end_time', s.end_time, "
        "'scheduled_start', s.scheduled_start, "
        "'checkin_deadline', s.checkin_deadline, "
        "'scheduled_end', s.scheduled_end, "
        "'status', s.status"
        ")) "
        "FROM sessions s "
        "JOIN classes c ON s.class_id = c.id "
        "JOIN rooms r ON s.room_id = r.id "
        "WHERE s.teacher_id = ?;";

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, teacher_id);

    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Failed to retrieve sessions\"}\n");
        return;
    }

    const unsigned char *sessions =
        sqlite3_column_text(stmt, 0);

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"sessions\":%s}\n",
        sessions != NULL ? (const char *) sessions : "[]");

    sqlite3_finalize(stmt);
}

// API: GET /api/student/sessions
// Lay cac buoi hoc dang mo cua cac lop sinh vien da dang ky
void handle_get_student_sessions(
    struct mg_connection *c,
    struct mg_http_message *hm,
    sqlite3 *db) {

    int student_id = authenticate_user(hm, db);

    if (student_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Chi cho phep tai khoan sinh vien
    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "SELECT 1 FROM users "
        "WHERE id = ? AND role = 'student';",
        -1,
        &stmt,
        NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, student_id);

    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (result != SQLITE_ROW) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Student access required\"}\n");
        return;
    }

    // Chi lay buoi hoc dang mo cua lop da dang ky
    const char *sql =
        "SELECT json_group_array(json_object("
        "'id', s.id, "
        "'class_id', s.class_id, "
        "'class_name', cl.class_name, "
        "'subject_name', cl.subject_name, "
        "'room_id', s.room_id, "
        "'room_name', r.room_name, "
               "'start_time', s.start_time, "
        "'scheduled_start', s.scheduled_start, "
        "'checkin_deadline', s.checkin_deadline, "
        "'scheduled_end', s.scheduled_end, "
        "'status', s.status"
        ")) "
        "FROM sessions s "
        "JOIN classes cl ON s.class_id = cl.id "
        "JOIN rooms r ON s.room_id = r.id "
        "JOIN enrollments e ON e.class_id = s.class_id "
        "WHERE e.user_id = ? "
        "AND s.status IN ('scheduled', 'open') "
        "ORDER BY "
        "CASE WHEN s.status = 'scheduled' THEN s.scheduled_start "
        "ELSE s.start_time END ASC;";

    result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, student_id);

    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Failed to retrieve sessions\"}\n");
        return;
    }

    const unsigned char *sessions =
        sqlite3_column_text(stmt, 0);

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"sessions\":%s}\n",
        sessions != NULL ? (const char *) sessions : "[]");

    sqlite3_finalize(stmt);
}


void process_scheduled_sessions(sqlite3 *db) {
    const char *sql =
        "UPDATE sessions "
        "SET status = 'open', "
        "start_time = datetime('now','localtime') "
        "WHERE status = 'scheduled' "
        "AND scheduled_start IS NOT NULL "
        "AND datetime(scheduled_start) <= datetime('now','localtime');";

    char *error = NULL;

    if (sqlite3_exec(db, sql, NULL, NULL, &error) != SQLITE_OK) {
        printf("[SCHEDULER] Open session error: %s\n",
               error ? error : sqlite3_errmsg(db));
        sqlite3_free(error);
        return;
    }

    int changed = sqlite3_changes(db);

    if (changed > 0) {
        printf("[SCHEDULER] Opened %d scheduled session(s)\n",
               changed);
    }
}


// 2. Tu dong danh dau vang sau han check-in
void process_attendance_deadlines(sqlite3 *db) {
    const char *sql =
        "INSERT OR IGNORE INTO session_absences "
        "(session_id, student_id, marked_at, status) "
        "SELECT s.id, e.user_id, "
        "datetime('now','localtime'), 'absent' "
        "FROM sessions s "
        "JOIN enrollments e ON e.class_id = s.class_id "
        "WHERE s.status = 'open' "
        "AND s.checkin_deadline IS NOT NULL "
        "AND datetime(s.checkin_deadline) < datetime('now','localtime') "
        "AND NOT EXISTS ("
        "    SELECT 1 FROM attendance a "
        "    WHERE a.session_id = s.id "
        "    AND a.student_id = e.user_id"
        ");";

    char *error = NULL;

    if (sqlite3_exec(db, sql, NULL, NULL, &error) != SQLITE_OK) {
        printf("[SCHEDULER] Absence marking error: %s\n",
               error ? error : sqlite3_errmsg(db));
        sqlite3_free(error);
        return;
    }

    int changed = sqlite3_changes(db);

    if (changed > 0) {
        printf("[SCHEDULER] Marked %d student(s) absent\n",
               changed);
    }
}


// 3. Tu dong dong buoi hoc khi het gio
void process_session_closures(sqlite3 *db) {
    const char *sql =
        "UPDATE sessions "
        "SET status = 'closed', "
        "end_time = datetime('now','localtime') "
        "WHERE status = 'open' "
        "AND scheduled_end IS NOT NULL "
        "AND datetime(scheduled_end) <= datetime('now','localtime');";

    char *error = NULL;

    if (sqlite3_exec(db, sql, NULL, NULL, &error) != SQLITE_OK) {
        printf("[SCHEDULER] Close session error: %s\n",
               error ? error : sqlite3_errmsg(db));
        sqlite3_free(error);
        return;
    }

    int changed = sqlite3_changes(db);

    if (changed > 0) {
        printf("[SCHEDULER] Closed %d session(s)\n",
               changed);
    }
}

void handle_close_session(struct mg_connection *c,
                          struct mg_http_message *hm,
                          sqlite3 *db) {
    int teacher_id = authenticate_user(hm, db);

    if (teacher_id < 0 || !is_teacher(db, teacher_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or teacher access required\"}\n");
        return;
    }

    double session_id = -1;

    if (!mg_json_get_num(hm->body, "$.session_id", &session_id) ||
        session_id <= 0 ||
        session_id != (int) session_id) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid session_id\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "UPDATE sessions "
        "SET status = 'closed', "
        "end_time = datetime('now','localtime') "
        "WHERE id = ? AND teacher_id = ? "
        "AND status = 'open';",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, (int) session_id);
    sqlite3_bind_int(stmt, 2, teacher_id);

    result = sqlite3_step(stmt);
    int changed = sqlite3_changes(db);

    sqlite3_finalize(stmt);

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Failed to close session\"}\n");
        return;
    }

    if (changed == 0) {
        mg_http_reply(c, 404,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Session not found or already closed\"}\n");
        return;
    }

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\","
        "\"message\":\"Session closed successfully\"}\n");
}
// Khởi động HTTP server
