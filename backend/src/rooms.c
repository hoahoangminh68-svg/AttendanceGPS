#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sqlite3.h>

#include "../include/rooms.h"
#include "../include/auth.h"
void handle_create_room(struct mg_connection *c,
                               struct mg_http_message *hm,
                               sqlite3 *db) {
    // Xac thuc tai khoan
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Chi giang vien duoc tao phong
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

    // Doc du lieu JSON
    char *room_name = mg_json_get_str(
        hm->body, "$.room_name"
    );

    double latitude = 0;
    double longitude = 0;
    double allowed_radius = 50;

    if (room_name == NULL ||
        !mg_json_get_num(hm->body, "$.latitude", &latitude) ||
        !mg_json_get_num(hm->body, "$.longitude", &longitude)) {

        if (room_name != NULL) mg_free(room_name);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing or invalid required fields\"}\n");
        return;
    }

    // Doc ban kinh neu client co gui
    double radius_value = 0;

    if (mg_json_get_num(
            hm->body, "$.allowed_radius", &radius_value)) {
        allowed_radius = radius_value;
    }

    // Kiem tra ten phong
    size_t name_len = strlen(room_name);
    int has_non_space = 0;

    for (size_t i = 0; i < name_len; i++) {
        if (!isspace((unsigned char) room_name[i])) {
            has_non_space = 1;
            break;
        }
    }

    if (!has_non_space || name_len > 100 ||
        latitude < -90 || latitude > 90 ||
        longitude < -180 || longitude > 180 ||
        allowed_radius <= 0 || allowed_radius > 10000) {

        mg_free(room_name);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid room data\"}\n");
        return;
    }

    // Luu phong hoc
    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "INSERT INTO rooms "
        "(room_name, latitude, longitude, allowed_radius) "
        "VALUES (?, ?, ?, ?);",
        -1,
        &stmt,
        NULL
    );

    if (result == SQLITE_OK) {
        sqlite3_bind_text(
            stmt, 1, room_name, -1, SQLITE_TRANSIENT
        );
        sqlite3_bind_double(stmt, 2, latitude);
        sqlite3_bind_double(stmt, 3, longitude);
        sqlite3_bind_double(stmt, 4, allowed_radius);

        result = sqlite3_step(stmt);
    }

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
    }

    mg_free(room_name);

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot create room\"}\n");
        return;
    }

    sqlite3_int64 room_id = sqlite3_last_insert_rowid(db);

    mg_http_reply(c, 201,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"room_id\":%lld}\n",
        (long long) room_id);
}
// API: PUT /api/rooms
void handle_update_room(struct mg_connection *c,
                               struct mg_http_message *hm,
                               sqlite3 *db) {
    // Xac thuc tai khoan
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Chi giang vien duoc cap nhat phong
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

    // Doc du lieu JSON
    double room_id_value = 0;
    double latitude = 0;
    double longitude = 0;
    double allowed_radius = 0;

    char *room_name = mg_json_get_str(
        hm->body, "$.room_name"
    );

    if (!mg_json_get_num(hm->body, "$.room_id", &room_id_value) ||
        room_id_value <= 0 ||
        room_id_value != (sqlite3_int64) room_id_value ||
        room_name == NULL ||
        !mg_json_get_num(hm->body, "$.latitude", &latitude) ||
        !mg_json_get_num(hm->body, "$.longitude", &longitude) ||
        !mg_json_get_num(hm->body, "$.allowed_radius", &allowed_radius)) {

        if (room_name != NULL) mg_free(room_name);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing or invalid required fields\"}\n");
        return;
    }

    // Kiem tra ten phong
    size_t name_len = strlen(room_name);
    int has_non_space = 0;

    for (size_t i = 0; i < name_len; i++) {
        if (!isspace((unsigned char) room_name[i])) {
            has_non_space = 1;
            break;
        }
    }

    if (!has_non_space || name_len > 100 ||
        latitude < -90 || latitude > 90 ||
        longitude < -180 || longitude > 180 ||
        allowed_radius <= 0 || allowed_radius > 10000) {

        mg_free(room_name);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid room data\"}\n");
        return;
    }

    // Kiem tra phong co ton tai khong
    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "SELECT 1 FROM rooms WHERE id = ?;",
        -1,
        &stmt,
        NULL
    );

    if (result == SQLITE_OK) {
        sqlite3_bind_int64(
            stmt, 1, (sqlite3_int64) room_id_value
        );
        result = sqlite3_step(stmt);
    }

    int room_exists = (result == SQLITE_ROW);

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
        stmt = NULL;
    }

    if (!room_exists) {
        mg_free(room_name);

        if (result == SQLITE_DONE) {
            mg_http_reply(c, 404,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Room not found\"}\n");
        } else {
            mg_http_reply(c, 500,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Database query failed\"}\n");
        }
        return;
    }

    // Cap nhat thong tin phong
    result = sqlite3_prepare_v2(
        db,
        "UPDATE rooms SET "
        "room_name = ?, "
        "latitude = ?, "
        "longitude = ?, "
        "allowed_radius = ? "
        "WHERE id = ?;",
        -1,
        &stmt,
        NULL
    );

    if (result == SQLITE_OK) {
        sqlite3_bind_text(
            stmt, 1, room_name, -1, SQLITE_TRANSIENT
        );
        sqlite3_bind_double(stmt, 2, latitude);
        sqlite3_bind_double(stmt, 3, longitude);
        sqlite3_bind_double(stmt, 4, allowed_radius);
        sqlite3_bind_int64(
            stmt, 5, (sqlite3_int64) room_id_value
        );

        result = sqlite3_step(stmt);
    }

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
    }

    mg_free(room_name);

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot update room\"}\n");
        return;
    }

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\",\"message\":\"Room updated successfully\"}\n");
}
// API: DELETE /api/rooms
void handle_delete_room(struct mg_connection *c,
                               struct mg_http_message *hm,
                               sqlite3 *db) {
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

    double room_id_value = 0;

    if (!mg_json_get_num(hm->body, "$.room_id", &room_id_value) ||
        room_id_value <= 0 ||
        room_id_value != (sqlite3_int64) room_id_value) {

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid room_id\"}\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "DELETE FROM rooms WHERE id = ?;",
        -1,
        &stmt,
        NULL
    );

    if (result == SQLITE_OK) {
        sqlite3_bind_int64(
            stmt, 1, (sqlite3_int64) room_id_value
        );
        result = sqlite3_step(stmt);
    }

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
    }

    if (result == SQLITE_DONE) {
        if (sqlite3_changes(db) == 0) {
            mg_http_reply(c, 404,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Room not found\"}\n");
            return;
        }

        mg_http_reply(c, 200,
            "Content-Type: application/json\r\n",
            "{\"status\":\"success\",\"message\":\"Room deleted successfully\"}\n");
        return;
    }

    if (result == SQLITE_CONSTRAINT ||
        (result & 0xFF) == SQLITE_CONSTRAINT) {
        mg_http_reply(c, 409,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Room is being used by an existing session\"}\n");
        return;
    }

    mg_http_reply(c, 500,
        "Content-Type: application/json\r\n",
        "{\"error\":\"Cannot delete room\"}\n");
}
// API: GET /api/rooms
void handle_get_rooms(struct mg_connection *c,
                             struct mg_http_message *hm,
                             sqlite3 *db) {
    // Kiem tra dang nhap
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    // Chi giao vien duoc xem danh sach phong
    if (!is_teacher(db, user_id)) {
        mg_http_reply(c, 403,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Teacher permission required\"}\n");
        return;
    }

    // Truy van danh sach phong
    const char *sql =
        "SELECT json_group_array("
        "json_object("
        "'id', id, "
        "'room_name', room_name, "
        "'latitude', latitude, "
        "'longitude', longitude, "
        "'allowed_radius', allowed_radius"
        ")) "
        "FROM rooms;";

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

    result = sqlite3_step(stmt);

    if (result == SQLITE_ROW) {
        const unsigned char *json =
            sqlite3_column_text(stmt, 0);

        mg_http_reply(c, 200,
            "Content-Type: application/json; charset=utf-8\r\n",
            "%s\n",
            json != NULL ? (const char *) json : "[]");
    } else {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot retrieve rooms\"}\n");
    }

    sqlite3_finalize(stmt);
}
