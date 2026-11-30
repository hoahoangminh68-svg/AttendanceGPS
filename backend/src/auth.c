#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <sqlite3.h>
#include <sodium.h>

#include "../include/auth.h"
static void free_register_data(char *full_name,
                               char *email,
                               char *password) {
    if (full_name != NULL) mg_free(full_name);
    if (email != NULL) mg_free(email);
    if (password != NULL) mg_free(password);
}

// Kiểm tra email ở mức cơ bản
static int is_valid_email(const char *email) {
    if (email == NULL) return 0;

    size_t len = strlen(email);

    if (len < 5 || len > 254) return 0;

    const char *at = strchr(email, '@');

    if (at == NULL || at == email) return 0;
    if (strchr(at + 1, '@') != NULL) return 0;
    if (strchr(at + 1, '.') == NULL) return 0;

    for (size_t i = 0; i < len; i++) {
        if (isspace((unsigned char) email[i])) {
            return 0;
        }
    }

    return 1;
}

// API: POST /api/auth/register

// API: POST /api/auth/register
void handle_register(struct mg_connection *c,
                            struct mg_http_message *hm,
                            sqlite3 *db) {
    if (hm->body.len > 4096) {
        mg_http_reply(c, 413,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Request body too large\"}\n");
        return;
    }

    // Lay du lieu tu JSON
    char *full_name = mg_json_get_str(hm->body, "$.full_name");
    char *student_code = mg_json_get_str(hm->body, "$.student_code");
    char *email = mg_json_get_str(hm->body, "$.email");
    char *password = mg_json_get_str(hm->body, "$.password");

    // Kiem tra du lieu bat buoc
    if (full_name == NULL || student_code == NULL ||
        email == NULL || password == NULL) {
        free_register_data(full_name, email, password);
        if (student_code != NULL) mg_free(student_code);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing required fields\"}\n");
        return;
    }

    size_t name_len = strlen(full_name);
    size_t student_code_len = strlen(student_code);
    size_t password_len = strlen(password);

    // Kiem tra ho ten
    if (name_len == 0 || name_len > 100) {
        free_register_data(full_name, email, password);
        mg_free(student_code);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid full name\"}\n");
        return;
    }

    // MSSV phai co 5-20 chu so
    if (student_code_len < 5 || student_code_len > 20) {
        free_register_data(full_name, email, password);
        mg_free(student_code);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid student code\"}\n");
        return;
    }

    for (size_t i = 0; i < student_code_len; i++) {
        if (!isdigit((unsigned char) student_code[i])) {
            free_register_data(full_name, email, password);
            mg_free(student_code);

            mg_http_reply(c, 400,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Student code must contain only digits\"}\n");
            return;
        }
    }

    // Kiem tra email
    if (!is_valid_email(email)) {
        free_register_data(full_name, email, password);
        mg_free(student_code);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid email\"}\n");
        return;
    }

    // Kiem tra mat khau
    if (password_len < 8 || password_len > 128) {
        free_register_data(full_name, email, password);
        mg_free(student_code);

        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Password must contain 8 to 128 characters\"}\n");
        return;
    }

    // Khoi tao libsodium
    if (sodium_init() < 0) {
        free_register_data(full_name, email, password);
        mg_free(student_code);

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Security initialization failed\"}\n");
        return;
    }

    // Bam mat khau bang Argon2id
    char password_hash[crypto_pwhash_STRBYTES];

    if (crypto_pwhash_str(
            password_hash,
            password,
            (unsigned long long) password_len,
            crypto_pwhash_OPSLIMIT_INTERACTIVE,
            crypto_pwhash_MEMLIMIT_INTERACTIVE
        ) != 0) {
        free_register_data(full_name, email, password);
        mg_free(student_code);

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Password hashing failed\"}\n");
        return;
    }

    // Them tai khoan sinh vien vao database
    const char *sql =
        "INSERT INTO users "
        "(full_name, student_code, email, password_hash, role) "
        "VALUES (?, ?, ?, ?, 'student');";

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        free_register_data(full_name, email, password);
        mg_free(student_code);
        sodium_memzero(password_hash, sizeof(password_hash));

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_text(stmt, 1, full_name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, student_code, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, email, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, password_hash, -1, SQLITE_TRANSIENT);

    result = sqlite3_step(stmt);
    int extended_error = sqlite3_extended_errcode(db);

    sqlite3_finalize(stmt);

    free_register_data(full_name, email, password);
    mg_free(student_code);
    sodium_memzero(password_hash, sizeof(password_hash));

    if (result == SQLITE_DONE) {
        mg_http_reply(c, 201,
            "Content-Type: application/json\r\n",
            "{\"status\":\"success\",\"message\":\"Account created\"}\n");

        printf("[AUTH] New student registered.\n");

    } else if ((extended_error & 0xFF) == SQLITE_CONSTRAINT) {
        mg_http_reply(c, 409,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Email or student code already exists\"}\n");

    } else {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Could not create account\"}\n");
    }
}


void handle_login(struct mg_connection *c,
                         struct mg_http_message *hm,
                         sqlite3 *db) {
    if (hm->body.len > 4096) {
        mg_http_reply(c, 413,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Request body too large\"}\n");
        return;
    }

    char *email = mg_json_get_str(hm->body, "$.email");
    char *password = mg_json_get_str(hm->body, "$.password");

    if (email == NULL || password == NULL) {
        free_register_data(NULL, email, password);
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Missing email or password\"}\n");
        return;
    }

    size_t password_len = strlen(password);

    if (!is_valid_email(email) ||
        password_len < 8 || password_len > 128) {
        free_register_data(NULL, email, password);
        mg_http_reply(c, 400,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid login data\"}\n");
        return;
    }

    if (sodium_init() < 0) {
        free_register_data(NULL, email, password);
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Security initialization failed\"}\n");
        return;
    }

    const char *sql =
        "SELECT id, password_hash, role "
        "FROM users WHERE email = ? LIMIT 1;";

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        free_register_data(NULL, email, password);
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Database error\"}\n");
        return;
    }

    sqlite3_bind_text(stmt, 1, email, -1, SQLITE_TRANSIENT);
    result = sqlite3_step(stmt);

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        free_register_data(NULL, email, password);

        if (result == SQLITE_DONE) {
            mg_http_reply(c, 401,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Invalid email or password\"}\n");
        } else {
            mg_http_reply(c, 500,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Database error\"}\n");
        }
        return;
    }

    int user_id = sqlite3_column_int(stmt, 0);

    const unsigned char *hash =
        sqlite3_column_text(stmt, 1);

    const unsigned char *db_role =
        sqlite3_column_text(stmt, 2);

    char password_hash[crypto_pwhash_STRBYTES];
    char role[16];

    if (hash == NULL || db_role == NULL ||
        strlen((const char *) hash) >= sizeof(password_hash) ||
        strlen((const char *) db_role) >= sizeof(role)) {

        sqlite3_finalize(stmt);
        free_register_data(NULL, email, password);

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid account data\"}\n");
        return;
    }

    snprintf(password_hash, sizeof(password_hash), "%s",
             (const char *) hash);

    snprintf(role, sizeof(role), "%s",
             (const char *) db_role);

    sqlite3_finalize(stmt);

    int verified = crypto_pwhash_str_verify(
        password_hash,
        password,
        (unsigned long long) password_len
    );

    sodium_memzero(password_hash, sizeof(password_hash));
    free_register_data(NULL, email, password);

    if (verified != 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Invalid email or password\"}\n");
        return;
    }

        // Tao token ngau nhien
    unsigned char token_bytes[32];
    char token[65];

    randombytes_buf(token_bytes, sizeof(token_bytes));

    sodium_bin2hex(
        token, sizeof(token),
        token_bytes, sizeof(token_bytes)
    );

    // Bam token de luu vao database
    unsigned char hash_bytes[32];
    char token_hash[65];

    crypto_generichash(
        hash_bytes, sizeof(hash_bytes),
        (const unsigned char *) token, strlen(token),
        NULL, 0
    );

    sodium_bin2hex(
        token_hash, sizeof(token_hash),
        hash_bytes, sizeof(hash_bytes)
    );

    // Luu phien dang nhap, het han sau 24 gio
    const char *session_sql =
        "INSERT INTO auth_sessions "
        "(token_hash, user_id, expires_at) "
        "VALUES (?, ?, datetime('now', '+24 hours'));";

    sqlite3_stmt *session_stmt = NULL;

    int session_result = sqlite3_prepare_v2(
        db, session_sql, -1, &session_stmt, NULL
    );

    if (session_result == SQLITE_OK) {
        sqlite3_bind_text(
            session_stmt, 1, token_hash, -1, SQLITE_TRANSIENT
        );

        sqlite3_bind_int(session_stmt, 2, user_id);

        session_result = sqlite3_step(session_stmt);
    }

    if (session_stmt != NULL) {
        sqlite3_finalize(session_stmt);
    }

    sodium_memzero(token_bytes, sizeof(token_bytes));
    sodium_memzero(hash_bytes, sizeof(hash_bytes));
    sodium_memzero(token_hash, sizeof(token_hash));

    if (session_result != SQLITE_DONE) {
        sodium_memzero(token, sizeof(token));

        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Cannot create login session\"}\n");
        return;
    }

    // Tra token cho frontend
    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\","
        "\"message\":\"Login successful\","
        "\"token\":\"%s\","
        "\"user\":{\"id\":%d,\"role\":\"%s\"}}\n",
        token, user_id, role);

    sodium_memzero(token, sizeof(token));

    printf("[AUTH] User %d logged in.\n", user_id);

    printf("[AUTH] User %d logged in.\n", user_id);
}


// Xac thuc token dang nhap
int authenticate_user(struct mg_http_message *hm,
                             sqlite3 *db) {
    struct mg_str *auth_header =
        mg_http_get_header(hm, "Authorization");

    if (auth_header == NULL || auth_header->len <= 7) {
        return -1;
    }

    // Kiem tra tien to Bearer
    if (memcmp(auth_header->buf, "Bearer ", 7) != 0) {
        return -1;
    }

    size_t token_len = auth_header->len - 7;

    // Token HEX tu 32 byte ngau nhien phai co 64 ky tu
    if (token_len != 64) {
        return -1;
    }

    char token_hash[65];
    unsigned char hash_bytes[32];

    if (crypto_generichash(
            hash_bytes, sizeof(hash_bytes),
            (const unsigned char *) auth_header->buf + 7,
            token_len, NULL, 0) != 0) {
        return -1;
    }

    sodium_bin2hex(
        token_hash, sizeof(token_hash),
        hash_bytes, sizeof(hash_bytes)
    );

    sodium_memzero(hash_bytes, sizeof(hash_bytes));

    const char *sql =
        "SELECT user_id FROM auth_sessions "
        "WHERE token_hash = ? "
        "AND expires_at > datetime('now') "
        "LIMIT 1;";

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db, sql, -1, &stmt, NULL
    );

    if (result != SQLITE_OK) {
        sodium_memzero(token_hash, sizeof(token_hash));
        return -1;
    }

    sqlite3_bind_text(
        stmt, 1, token_hash, -1, SQLITE_TRANSIENT
    );

    sodium_memzero(token_hash, sizeof(token_hash));

    result = sqlite3_step(stmt);

    int user_id = -1;

    if (result == SQLITE_ROW) {
        user_id = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);

    return user_id;
}
// Kiem tra tai khoan co quyen giang vien hay khong
int is_teacher(sqlite3 *db, int user_id) {
    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "SELECT 1 FROM users "
        "WHERE id = ? AND role = 'teacher';",
        -1,
        &stmt,
        NULL
    );

    if (result != SQLITE_OK) {
        return 0;
    }

    sqlite3_bind_int(stmt, 1, user_id);

    result = sqlite3_step(stmt);

    sqlite3_finalize(stmt);

    return result == SQLITE_ROW;
}

void handle_logout(struct mg_connection *c,
                   struct mg_http_message *hm,
                   sqlite3 *db) {
    int user_id = authenticate_user(hm, db);

    if (user_id < 0) {
        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Unauthorized or expired token\"}\n");
        return;
    }

    struct mg_str *auth_header =
        mg_http_get_header(hm, "Authorization");

    unsigned char hash_bytes[32];
    char token_hash[65];

    if (crypto_generichash(
            hash_bytes, sizeof(hash_bytes),
            (const unsigned char *) auth_header->buf + 7,
            64, NULL, 0) != 0) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Token processing failed\"}\n");
        return;
    }

    sodium_bin2hex(
        token_hash, sizeof(token_hash),
        hash_bytes, sizeof(hash_bytes)
    );

    sodium_memzero(hash_bytes, sizeof(hash_bytes));

    sqlite3_stmt *stmt = NULL;

    int result = sqlite3_prepare_v2(
        db,
        "DELETE FROM auth_sessions WHERE token_hash = ?;",
        -1, &stmt, NULL
    );

    if (result == SQLITE_OK) {
        sqlite3_bind_text(
            stmt, 1, token_hash, -1, SQLITE_TRANSIENT
        );
        result = sqlite3_step(stmt);
    }

    sodium_memzero(token_hash, sizeof(token_hash));

    if (stmt != NULL) {
        sqlite3_finalize(stmt);
    }

    if (result != SQLITE_DONE) {
        mg_http_reply(c, 500,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Logout failed\"}\n");
        return;
    }

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n",
        "{\"status\":\"success\","
        "\"message\":\"Logout successful\"}\n");
}