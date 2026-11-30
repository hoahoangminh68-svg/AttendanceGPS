#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sqlite3.h>
#include <math.h>

#include "../include/attendance.h"
#include "../include/auth.h"
// Tinh khoang cach GPS bang cong thuc Haversine (met)
static double calculate_distance(double lat1, double lon1,
                                 double lat2, double lon2) {
    const double earth_radius = 6371000.0;
    const double pi = 3.14159265358979323846;

    double dlat = (lat2 - lat1) * pi / 180.0;
    double dlon = (lon2 - lon1) * pi / 180.0;

    lat1 = lat1 * pi / 180.0;
    lat2 = lat2 * pi / 180.0;

    double a = sin(dlat / 2) * sin(dlat / 2) +
               cos(lat1) * cos(lat2) *
               sin(dlon / 2) * sin(dlon / 2);

    double c = 2 * atan2(sqrt(a), sqrt(1 - a));

    return earth_radius * c;
}

// API: POST /api/attendance/checkin
void handle_gps_checkin(struct mg_connection *c,
                               struct mg_http_message *hm,
                               sqlite3 *db) {
    int student_id = authenticate_user(hm, db);

    if (student_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Kiem tra tai khoan co phai sinh vien
    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "SELECT role FROM users WHERE id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, student_id);
    result = sqlite3_step(stmt);

    int is_student = 0;

    if (result == SQLITE_ROW) {
        const unsigned char *role = sqlite3_column_text(stmt, 0);
        if (role != NULL && strcmp((const char *) role, "student") == 0) {
            is_student = 1;
        }
    }

    sqlite3_finalize(stmt);

    if (!is_student) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Student access required\"}\n");
        return;
    }

    // Doc du lieu GPS
    double session_id = 0;
    double latitude = 0;
    double longitude = 0;
    double gps_accuracy = 0;

    int has_accuracy = mg_json_get_num(
        hm->body, "$.gps_accuracy", &gps_accuracy
    );

    if (!mg_json_get_num(hm->body, "$.session_id", &session_id) ||
        !mg_json_get_num(hm->body, "$.latitude", &latitude) ||
        !mg_json_get_num(hm->body, "$.longitude", &longitude) ||
        !isfinite(session_id) ||
        !isfinite(latitude) ||
        !isfinite(longitude) ||
        session_id <= 0 ||
        session_id != (int) session_id ||
        latitude < -90 || latitude > 90 ||
        longitude < -180 || longitude > 180 ||
        (has_accuracy && (!isfinite(gps_accuracy) ||
                          gps_accuracy < 0))) {

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid GPS or session data\"}\n");
        return;
    }

    // Lay thong tin buoi hoc va phong hoc
        result = sqlite3_prepare_v2(
        db,
        "SELECT s.class_id, s.status, "
        "r.latitude, r.longitude, r.allowed_radius, "
        "s.scheduled_start, s.checkin_deadline, "
        "CASE WHEN s.scheduled_start IS NOT NULL "
        "AND datetime('now','localtime') >= "
        "datetime(s.scheduled_start, '+10 minutes') "
        "THEN 1 ELSE 0 END, "
        "CASE WHEN s.checkin_deadline IS NOT NULL "
        "AND datetime('now','localtime') > "
        "datetime(s.checkin_deadline) "
        "THEN 1 ELSE 0 END "
        "FROM sessions s "
        "JOIN rooms r ON s.room_id = r.id "
        "WHERE s.id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, (int) session_id);
    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        mg_http_reply(c, 404,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Session not found\"}\n");
        return;
    }

       int class_id = sqlite3_column_int(stmt, 0);

    const unsigned char *status = sqlite3_column_text(stmt, 1);
    int session_open = status != NULL &&
        strcmp((const char *) status, "open") == 0;

    double room_latitude = sqlite3_column_double(stmt, 2);
    double room_longitude = sqlite3_column_double(stmt, 3);
    double allowed_radius = sqlite3_column_double(stmt, 4);

    int is_late = sqlite3_column_int(stmt, 7);
    int deadline_passed = sqlite3_column_int(stmt, 8);

    sqlite3_finalize(stmt);

       if (!session_open) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Session is closed\"}\n");
        return;
    }

    if (deadline_passed) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Check-in deadline has passed\"}\n");
        return;
    }

    // Kiem tra sinh vien da dang ky lop
    result = sqlite3_prepare_v2(
        db,
        "SELECT 1 FROM enrollments "
        "WHERE user_id = ? AND class_id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, student_id);
    sqlite3_bind_int(stmt, 2, class_id);

    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (result != SQLITE_ROW) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Student is not enrolled in this class\"}\n");
        return;
    }

    // Tinh khoang cach den phong hoc
    double distance = calculate_distance(
        latitude, longitude,
        room_latitude, room_longitude
    );

    if (distance > allowed_radius) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"You are outside the allowed area\","
            "\"distance\":%.2f,\"allowed_radius\":%.2f}\n",
            distance, allowed_radius);
        return;
    }

    // Ghi nhan diem danh
    result = sqlite3_prepare_v2(
        db,
        "INSERT INTO attendance "
        "(session_id, student_id, checkin_time, "
        "latitude, longitude, gps_accuracy, distance, status) "
               "VALUES (?, ?, datetime('now','localtime'), "
        "?, ?, ?, ?, ?);",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, (int) session_id);
    sqlite3_bind_int(stmt, 2, student_id);
    sqlite3_bind_double(stmt, 3, latitude);
    sqlite3_bind_double(stmt, 4, longitude);

    if (has_accuracy) {
        sqlite3_bind_double(stmt, 5, gps_accuracy);
    } else {
        sqlite3_bind_null(stmt, 5);
    }

    sqlite3_bind_double(stmt, 6, distance);
    sqlite3_bind_text(
        stmt, 7,
        is_late ? "late" : "present",
        -1, SQLITE_STATIC
    );

    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (result != SQLITE_DONE) {
        if ((result & 0xFF) == SQLITE_CONSTRAINT) {
            mg_http_reply(c, 409,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Attendance already recorded\"}\n");
            return;
        }

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Failed to record attendance\"}\n");
        return;
    }

        mg_http_reply(c, 201,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\","
        "\"message\":\"Attendance recorded successfully\","
        "\"attendance_status\":\"%s\","
        "\"distance\":%.2f}\n",
        is_late ? "late" : "present",
        distance);
}
// API: POST /api/attendance/checkout
void handle_gps_checkout(struct mg_connection *c,
                                struct mg_http_message *hm,
                                sqlite3 *db) {
    int student_id = authenticate_user(hm, db);

    if (student_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    // Kiem tra tai khoan co phai sinh vien
    int result = sqlite3_prepare_v2(
        db,
        "SELECT role FROM users WHERE id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, student_id);
    result = sqlite3_step(stmt);

    int is_student = 0;

    if (result == SQLITE_ROW) {
        const unsigned char *role = sqlite3_column_text(stmt, 0);
        if (role != NULL &&
            strcmp((const char *) role, "student") == 0) {
            is_student = 1;
        }
    }

    sqlite3_finalize(stmt);

    if (!is_student) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Student access required\"}\n");
        return;
    }

    // Doc du lieu GPS
    double session_id = 0;
    double latitude = 0;
    double longitude = 0;
    double gps_accuracy = 0;

    int has_accuracy = mg_json_get_num(
        hm->body, "$.gps_accuracy", &gps_accuracy
    );

    if (!mg_json_get_num(hm->body, "$.session_id", &session_id) ||
        !mg_json_get_num(hm->body, "$.latitude", &latitude) ||
        !mg_json_get_num(hm->body, "$.longitude", &longitude) ||
        !isfinite(session_id) ||
        !isfinite(latitude) ||
        !isfinite(longitude) ||
        session_id <= 0 ||
        session_id != (int) session_id ||
        latitude < -90 || latitude > 90 ||
        longitude < -180 || longitude > 180 ||
        (has_accuracy && (!isfinite(gps_accuracy) ||
                          gps_accuracy < 0))) {

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid GPS or session data\"}\n");
        return;
    }

    // Lay thong tin buoi hoc, phong hoc va lan check-in
    result = sqlite3_prepare_v2(
        db,
        "SELECT s.status, "
        "r.latitude, r.longitude, r.allowed_radius, "
        "a.checkout_time "
        "FROM attendance a "
        "JOIN sessions s ON s.id = a.session_id "
        "JOIN rooms r ON r.id = s.room_id "
        "WHERE a.session_id = ? AND a.student_id = ?;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, (int) session_id);
    sqlite3_bind_int(stmt, 2, student_id);

    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"You have not checked in for this session\"}\n");
        return;
    }

    const unsigned char *status = sqlite3_column_text(stmt, 0);

    int session_open = status != NULL &&
        strcmp((const char *) status, "open") == 0;

    double room_latitude = sqlite3_column_double(stmt, 1);
    double room_longitude = sqlite3_column_double(stmt, 2);
    double allowed_radius = sqlite3_column_double(stmt, 3);

    int already_checked_out =
        sqlite3_column_type(stmt, 4) != SQLITE_NULL;

    sqlite3_finalize(stmt);

    if (!session_open) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Session is closed\"}\n");
        return;
    }

    if (already_checked_out) {
        mg_http_reply(c, 409,
            "Content-Type: application/json\r\n",
            "{\"error\":\"You have already checked out\"}\n");
        return;
    }

    // Tinh khoang cach den phong hoc
    double distance = calculate_distance(
        latitude, longitude,
        room_latitude, room_longitude
    );

    if (distance > allowed_radius) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"You are outside the allowed area\","
            "\"distance\":%.2f,\"allowed_radius\":%.2f}\n",
            distance, allowed_radius);
        return;
    }

    // Cap nhat thong tin check-out
    result = sqlite3_prepare_v2(
        db,
        "UPDATE attendance SET "
        "checkout_time = datetime('now','localtime'), "
        "checkout_latitude = ?, "
        "checkout_longitude = ?, "
        "checkout_gps_accuracy = ?, "
        "checkout_distance = ? "
        "WHERE session_id = ? "
        "AND student_id = ? "
        "AND checkout_time IS NULL;",
        -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_double(stmt, 1, latitude);
    sqlite3_bind_double(stmt, 2, longitude);

    if (has_accuracy) {
        sqlite3_bind_double(stmt, 3, gps_accuracy);
    } else {
        sqlite3_bind_null(stmt, 3);
    }

    sqlite3_bind_double(stmt, 4, distance);
    sqlite3_bind_int(stmt, 5, (int) session_id);
    sqlite3_bind_int(stmt, 6, student_id);

    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (result != SQLITE_DONE || sqlite3_changes(db) == 0) {
        mg_http_reply(c, 409,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unable to record checkout\"}\n");
        return;
    }

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\","
        "\"message\":\"Checkout recorded successfully\","
        "\"distance\":%.2f}\n",
        distance);
}

// API: GET /api/attendance/my
void handle_get_my_attendance(struct mg_connection *c,
                                     struct mg_http_message *hm,
                                     sqlite3 *db) {
    int student_id = authenticate_user(hm, db);

    if (student_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "SELECT json_group_array(json_object("
        "'attendance_id', a.id, "
        "'session_id', s.id, "
        "'class_name', cl.class_name, "
        "'subject_name', cl.subject_name, "
        "'room_name', r.room_name, "
                "'checkin_time', a.checkin_time, "
        "'checkout_time', a.checkout_time, "
        "'latitude', a.latitude, "
        "'longitude', a.longitude, "
        "'gps_accuracy', a.gps_accuracy, "
        "'distance', a.distance, "
        "'checkout_latitude', a.checkout_latitude, "
        "'checkout_longitude', a.checkout_longitude, "
        "'checkout_gps_accuracy', a.checkout_gps_accuracy, "
        "'checkout_distance', a.checkout_distance, "
        "'status', a.status, "
        "'session_status', s.status"
        ")) "
        "FROM attendance a "
        "JOIN sessions s ON a.session_id = s.id "
        "JOIN classes cl ON s.class_id = cl.id "
        "JOIN rooms r ON s.room_id = r.id "
        "WHERE a.student_id = ? "
        "ORDER BY a.checkin_time DESC;",
        -1, &stmt, NULL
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
            "{\"error\":\"Failed to retrieve attendance history\"}\n");
        return;
    }

    const unsigned char *history =
        sqlite3_column_text(stmt, 0);

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"attendance\":%s}\n",
        history != NULL ? (const char *) history : "[]");

    sqlite3_finalize(stmt);
}

#include <stdlib.h>

// API: GET /api/attendance/session
void handle_get_session_attendance(
    struct mg_connection *c,
    struct mg_http_message *hm,
    sqlite3 *db) {

    int teacher_id = authenticate_user(hm, db);

    if (teacher_id < 0 || !is_teacher(db, teacher_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or teacher access required\"}\n");
        return;
    }

    char session_id_str[32];

   int len = mg_http_get_var(
    &hm->query, "session_id",
    session_id_str, sizeof(session_id_str)
);

    if (len <= 0) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing session_id\"}\n");
        return;
    }

    char *endptr = NULL;
    long session_id = strtol(session_id_str, &endptr, 10);

    if (*endptr != '\0' || session_id <= 0 ||
        session_id > 2147483647L) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid session_id\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

        const char *sql =
        "SELECT json_object("
        "'session_id', s.id, "
        "'class_id', s.class_id, "
        "'status', s.status, "
        "'students', json(("
            "SELECT json_group_array(json_object("
                "'student_id', u.id, "
                "'student_code', u.student_code, "
                "'full_name', u.full_name, "
                "'checkin_time', a.checkin_time, "
                "'checkout_time', a.checkout_time, "
                "'latitude', a.latitude, "
                "'longitude', a.longitude, "
                "'gps_accuracy', a.gps_accuracy, "
                "'distance', a.distance, "
                "'checkout_latitude', a.checkout_latitude, "
                "'checkout_longitude', a.checkout_longitude, "
                "'checkout_gps_accuracy', a.checkout_gps_accuracy, "
                "'checkout_distance', a.checkout_distance, "
                "'status', COALESCE(a.status, sa.status, 'not_checked_in')"
            ")) "
            "FROM enrollments e "
            "JOIN users u ON u.id = e.user_id "
            "LEFT JOIN attendance a "
                "ON a.session_id = s.id AND a.student_id = u.id "
            "LEFT JOIN session_absences sa "
                "ON sa.session_id = s.id AND sa.student_id = u.id "
           "WHERE e.class_id = s.class_id"
")) "
") "
"FROM sessions s "
        "WHERE s.id = ? AND s.teacher_id = ?;";
        

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, (int) session_id);
    sqlite3_bind_int(stmt, 2, teacher_id);

    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Failed to retrieve attendance\"}\n");
        return;
    }

    const unsigned char *data =
        sqlite3_column_text(stmt, 0);

    if (data == NULL) {
        sqlite3_finalize(stmt);

        mg_http_reply(c, 404,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Session not found\"}\n");
        return;
    }

   mg_http_reply(c, 200,
    "Content-Type: application/json\r\n",
    "%s\n",
    (const char *) data);

    sqlite3_finalize(stmt);
}

// API: GET /api/attendance/statistics
void handle_get_attendance_statistics(
    struct mg_connection *c,
    struct mg_http_message *hm,
    sqlite3 *db) {

    int teacher_id = authenticate_user(hm, db);

    if (teacher_id < 0 || !is_teacher(db, teacher_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or teacher access required\"}\n");
        return;
    }

    char session_id_str[32];

    int len = mg_http_get_var(
        &hm->query, "session_id",
        session_id_str, sizeof(session_id_str)
    );

    if (len <= 0) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing session_id\"}\n");
        return;
    }

    char *endptr = NULL;
    long session_id = strtol(session_id_str, &endptr, 10);

    if (*endptr != '\0' || session_id <= 0 ||
        session_id > 2147483647L) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid session_id\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    const char *sql =
        "SELECT "
        "COUNT(e.user_id), "
        "COALESCE(SUM(CASE WHEN a.id IS NOT NULL "
        "THEN 1 ELSE 0 END), 0) "
        "FROM sessions s "
        "LEFT JOIN enrollments e ON e.class_id = s.class_id "
        "LEFT JOIN attendance a "
        "ON a.session_id = s.id AND a.student_id = e.user_id "
        "WHERE s.id = ? AND s.teacher_id = ? "
        "GROUP BY s.id;";

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, (int) session_id);
    sqlite3_bind_int(stmt, 2, teacher_id);

    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);

        if (result == SQLITE_DONE) {
            mg_http_reply(c, 404,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Session not found\"}\n");
        } else {
            mg_http_reply(c, 500,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Failed to calculate statistics\"}\n");
        }
        return;
    }

    int total_students = sqlite3_column_int(stmt, 0);
    int present_count = sqlite3_column_int(stmt, 1);
    int absent_count = total_students - present_count;

    double attendance_rate = 0.0;

    if (total_students > 0) {
        attendance_rate =
            (double) present_count / total_students * 100.0;
    }

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{"
        "\"status\":\"success\","
        "\"session_id\":%ld,"
        "\"total_students\":%d,"
        "\"present_count\":%d,"
        "\"absent_count\":%d,"
        "\"attendance_rate\":%.2f"
        "}\n",
        session_id,
        total_students,
        present_count,
        absent_count,
        attendance_rate);

    sqlite3_finalize(stmt);
}

