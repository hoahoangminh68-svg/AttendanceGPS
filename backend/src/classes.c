#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sqlite3.h>

#include "../include/classes.h"
#include "../include/auth.h"
void handle_create_class(struct mg_connection *c,
                                struct mg_http_message *hm,
                                sqlite3 *db) {
    // Kiem tra token
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Kiem tra quyen giang vien
    if (!is_teacher(db, user_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Teacher permission required\"}\n");
        return;
    }

    // Gioi han kich thuoc JSON
    if (hm->body.len > 4096) {
        mg_http_reply(c, 413,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Request body too large\"}\n");
        return;
    }

    // Lay du lieu JSON
    char *class_name = mg_json_get_str(hm->body, "$.class_name");
    char *subject_name = mg_json_get_str(hm->body, "$.subject_name");

    if (class_name == NULL || subject_name == NULL) {
        if (class_name != NULL) mg_free(class_name);
        if (subject_name != NULL) mg_free(subject_name);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing required fields\"}\n");
        return;
    }

    size_t class_len = strlen(class_name);
    size_t subject_len = strlen(subject_name);

    if (class_len == 0 || class_len > 100 ||
        subject_len == 0 || subject_len > 100) {
        mg_free(class_name);
        mg_free(subject_name);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid class or subject name\"}\n");
        return;
    }

    // Luu lop hoc
    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "INSERT INTO classes (class_name, subject_name, teacher_id) "
        "VALUES (?, ?, ?);",
        -1,
        &stmt,
        NULL
    );

    if (result == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, class_name, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, subject_name, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 3, user_id);

        result = sqlite3_step(stmt);
    }

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
    }

    mg_free(class_name);
    mg_free(subject_name);

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot create class\"}\n");
        return;
    }

    sqlite3_int64 class_id = sqlite3_last_insert_rowid(db);

    mg_http_reply(c, 201,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"class_id\":%lld}\n",
        (long long) class_id);
}

// API: GET /api/classes
void handle_get_classes(struct mg_connection *c,
                               struct mg_http_message *hm,
                               sqlite3 *db) {
    // Kiem tra token dang nhap
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Xac dinh vai tro nguoi dung
    int teacher = is_teacher(db, user_id);

    const char *sql;

    if (teacher) {
        // Giao vien chi xem lop do minh tao
        sql =
            "SELECT json_group_array("
            "json_object("
            "'id', id, "
            "'class_name', class_name, "
            "'subject_name', subject_name"
            ")) "
            "FROM classes "
            "WHERE teacher_id = ?;";
    } else {
        // Sinh vien chi xem lop da dang ky
        sql =
            "SELECT json_group_array("
            "json_object("
            "'id', c.id, "
            "'class_name', c.class_name, "
            "'subject_name', c.subject_name"
            ")) "
            "FROM classes c "
            "JOIN enrollments e ON c.id = e.class_id "
            "WHERE e.user_id = ?;";
    }

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int(stmt, 1, user_id);

    result = sqlite3_step(stmt);

    if (result == SQLITE_ROW) {
        const unsigned char *json =
            sqlite3_column_text(stmt, 0);

        mg_http_reply(c, 200,
            "Content-Type: application/json; charset=utf-8\r\n",
            "{\"classes\":%s}\n",
            json != NULL ? (const char *) json : "[]");
    } else {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot retrieve classes\"}\n");
    }

    sqlite3_finalize(stmt);
}

// API: POST /api/enrollments
void handle_enroll_student(struct mg_connection *c,
                                  struct mg_http_message *hm,
                                  sqlite3 *db) {
    // Kiem tra dang nhap
    int teacher_id = authenticate_user(hm, db);

    if (teacher_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Chi giao vien moi duoc them sinh vien
    if (!is_teacher(db, teacher_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Teacher permission required\"}\n");
        return;
    }

    // Gioi han kich thuoc JSON
    if (hm->body.len > 4096) {
        mg_http_reply(c, 413,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Request body too large\"}\n");
        return;
    }

    
    // Doc class_id va student_code
    double class_value = 0;

    if (!mg_json_get_num(hm->body, "$.class_id", &class_value) ||
        !(class_value >= 1 && class_value <= 2147483647) ||
        class_value != (sqlite3_int64) class_value) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid class_id\"}\n");
        return;
    }

    char *student_code = mg_json_get_str(
        hm->body, "$.student_code"
    );

    if (student_code == NULL ||
        strlen(student_code) < 5 ||
        strlen(student_code) > 20) {
        if (student_code != NULL) mg_free(student_code);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid student_code\"}\n");
        return;
    }

    sqlite3_int64 class_id = (sqlite3_int64) class_value;

    const char *sql =
        "INSERT INTO enrollments (user_id, class_id) "
        "SELECT u.id, ? "
        "FROM users u "
        "JOIN classes cl ON cl.id = ? "
        "WHERE u.student_code = ? "
        "AND u.role = 'student' "
        "AND cl.teacher_id = ?;";

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_free(student_code);
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int64(stmt, 1, class_id);
    sqlite3_bind_int64(stmt, 2, class_id);
    sqlite3_bind_text(stmt, 3, student_code, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, teacher_id);

    result = sqlite3_step(stmt);
    int changes = sqlite3_changes(db);
    int extended_error = sqlite3_extended_errcode(db);

    sqlite3_finalize(stmt);
    mg_free(student_code);

    if (result == SQLITE_CONSTRAINT ||
        (result != SQLITE_DONE &&
         extended_error == SQLITE_CONSTRAINT_UNIQUE)) {
        mg_http_reply(c, 409,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Student already enrolled\"}\n");
        return;
    }

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Enrollment failed\"}\n");
        return;
    }

    if (changes == 0) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Student or class not found\"}\n");
        return;
    }

    mg_http_reply(c, 201,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"message\":\"Student enrolled\"}\n");
     }


// API: GET /api/classes/students?class_id=1
void handle_get_class_students(struct mg_connection *c,
                                      struct mg_http_message *hm,
                                      sqlite3 *db) {
    // Kiem tra dang nhap
    int teacher_id = authenticate_user(hm, db);

    if (teacher_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Chi giao vien duoc xem danh sach sinh vien
    if (!is_teacher(db, teacher_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Teacher permission required\"}\n");
        return;
    }

    // Doc class_id tu query string
    char class_id_str[32];

    int len = mg_http_get_var(
        &hm->query, "class_id",
        class_id_str, sizeof(class_id_str)
    );

    if (len <= 0 || len >= (int) sizeof(class_id_str)) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing or invalid class_id\"}\n");
        return;
    }

    char *endptr = NULL;
    long class_id = strtol(class_id_str, &endptr, 10);

    if (endptr == class_id_str || *endptr != '\0' ||
        class_id <= 0 || class_id > 2147483647L) {
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"class_id must be a positive integer\"}\n");
        return;
    }

    // Chi xem lop do giao vien tao
    const char *sql =
        "SELECT json_group_array("
        "json_object("
        "'id', u.id, "
        "'student_code', u.student_code, "
        "'full_name', u.full_name, "
        "'email', u.email"
        ")) "
        "FROM enrollments e "
        "JOIN users u ON u.id = e.user_id "
        "JOIN classes cl ON cl.id = e.class_id "
        "WHERE e.class_id = ? "
        "AND cl.teacher_id = ? "
        "AND u.role = 'student';";

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database query failed\"}\n");
        return;
    }

    sqlite3_bind_int64(stmt, 1, (sqlite3_int64) class_id);
    sqlite3_bind_int(stmt, 2, teacher_id);

    result = sqlite3_step(stmt);

    if (result == SQLITE_ROW) {
        const unsigned char *json =
            sqlite3_column_text(stmt, 0);

        mg_http_reply(c, 200,
            "Content-Type: application/json; charset=utf-8\r\n",
            "{\"students\":%s}\n",
            json != NULL ? (const char *) json : "[]");
    } else {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot retrieve students\"}\n");
    }

    sqlite3_finalize(stmt);
}

// Xử lý HTTP request

