#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <sqlite3.h>
#include <sodium.h>
#include <math.h>

#include "../include/server.h"
#include "../include/auth.h"
#include "../include/classes.h"
#include "../include/rooms.h"
#include "../include/sessions.h"
#include "../include/attendance.h"
#include "../third_party/mongoose.h"
// Function prototypes

// Giải phóng dữ liệu JSON sau khi sử dụng
// API: POST /api/classes
// API: POST /api/rooms
// API: POST /api/sessions
#include <math.h>

static void handle_request(struct mg_connection *c,
                           int ev,
                           void *ev_data) {
    if (ev != MG_EV_HTTP_MSG) {
        return;
    }

    struct mg_http_message *hm =
        (struct mg_http_message *) ev_data;
        printf("[DEBUG] METHOD: %.*s | URI: %.*s\n",
       (int) hm->method.len, hm->method.buf,
       (int) hm->uri.len, hm->uri.buf);
    // Phuc vu frontend (HTML, CSS, JavaScript)
    // Cac request /api/ tiep tuc xu ly bang API router
    if (hm->uri.len < 5 ||
        memcmp(hm->uri.buf, "/api/", 5) != 0) {

   struct mg_http_serve_opts opts = {
    .root_dir = "C:/Users/admin/Documents/attendance-system-c/frontend",
    .enable_dir_listing = false
};

if (mg_strcmp(hm->uri, mg_str("/")) == 0) {
    mg_http_serve_file(c, hm, "../frontend/index.html", &opts);
} else {
    mg_http_serve_dir(c, hm, &opts);
}
return;
    }
    sqlite3 *db = (sqlite3 *) c->fn_data;

    // GET /api/health
    if (mg_strcmp(hm->uri, mg_str("/api/health")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        sqlite3_stmt *stmt = NULL;

        int result = sqlite3_prepare_v2(
            db, "SELECT 1;", -1, &stmt, NULL
        );

        if (result == SQLITE_OK &&
            sqlite3_step(stmt) == SQLITE_ROW) {

            mg_http_reply(c, 200,
                "Content-Type: application/json\r\n",
                "{\"status\":\"ok\",\"database\":\"connected\"}\n");

        } else {
            mg_http_reply(c, 500,
                "Content-Type: application/json\r\n",
                "{\"status\":\"error\",\"database\":\"disconnected\"}\n");
        }

        if (stmt != NULL) {
            sqlite3_finalize(stmt);
        }
            // GET /api/classes
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/classes")) == 0 &&
               mg_strcmp(hm->method, mg_str("GET")) == 0) {

        handle_get_classes(c, hm, db);
        return;
            // GET /api/classes/students
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/classes/students")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        handle_get_class_students(c, hm, db);
        return;
            // POST /api/enrollments
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/enrollments")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        handle_enroll_student(c, hm, db);
        return;
    // POST /api/classes
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/classes")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        handle_create_class(c, hm, db);

    // POST /api/auth/register
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/auth/register")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

                handle_register(c, hm, db);

    // POST /api/auth/login
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/auth/login")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

               handle_login(c, hm, db);

    // GET /api/auth/me
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/auth/me")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        int user_id = authenticate_user(hm, db);

        if (user_id < 0) {
            mg_http_reply(c, 401,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Unauthorized or expired token\"}\n");
            return;
        }

        mg_http_reply(c, 200,
            "Content-Type: application/json\r\n",
            "{\"status\":\"success\",\"user_id\":%d}\n",
            user_id);

    // POST /api/auth/logout
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/auth/logout")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

       handle_logout(c, hm, db);
return;

              // GET, POST va PUT /api/rooms
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/rooms")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
            handle_create_room(c, hm, db);
            return;
        }

        if (mg_strcmp(hm->method, mg_str("GET")) == 0) {
            handle_get_rooms(c, hm, db);
            return;
        }

        if (mg_strcmp(hm->method, mg_str("PUT")) == 0) {
            handle_update_room(c, hm, db);
            return;
        }
if (mg_strcmp(hm->method, mg_str("DELETE")) == 0) {
    handle_delete_room(c, hm, db);
    return;
}
               mg_http_reply(c, 405,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Method not allowed\"}\n");
        return;

    
   
    // GET /api/student/sessions
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/student/sessions")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) == 0) {
            handle_get_student_sessions(c, hm, db);
            return;
        }

        mg_http_reply(c, 405,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Method not allowed\"}\n");
        return;

        // GET, POST, PUT /api/sessions
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/sessions")) == 0) {

        // POST: Tao buoi hoc
        if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
            handle_create_session(c, hm, db);
            return;
        }

        // GET: Lay danh sach buoi hoc
        if (mg_strcmp(hm->method, mg_str("GET")) == 0) {
            handle_get_sessions(c, hm, db);
            return;
        }

        // PUT: Dong buoi hoc
       // PUT: Dong buoi hoc
if (mg_strcmp(hm->method, mg_str("PUT")) == 0) {
    handle_close_session(c, hm, db);
    return;
}

        mg_http_reply(c, 405,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Method not allowed\"}\n");
        return;
    // POST /api/attendance/checkin
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/attendance/checkin")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

               handle_gps_checkin(c, hm, db);
        return;

    // POST /api/attendance/checkout
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/attendance/checkout")) == 0) {

        if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        handle_gps_checkout(c, hm, db);
        return;

    // GET /api/attendance/my
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/attendance/my")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

                handle_get_my_attendance(c, hm, db);
        return;

    // GET /api/attendance/session
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/attendance/session")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        handle_get_session_attendance(c, hm, db);
        return;
    // GET /api/attendance/statistics
    } else if (mg_strcmp(hm->uri,
                         mg_str("/api/attendance/statistics")) == 0) {

        if (mg_strcmp(hm->method, mg_str("GET")) != 0) {
            mg_http_reply(c, 405,
                "Content-Type: application/json\r\n",
                "{\"error\":\"Method not allowed\"}\n");
            return;
        }

        handle_get_attendance_statistics(c, hm, db);
        return;
    } else {
        mg_http_reply(c, 404,
            "Content-Type: application/json\r\n",
            "{\"error\":\"Not found\"}\n");
    }
}

// ============================================================
// ATTENDGPS SCHEDULER
// ============================================================

// 1. Tu dong mo buoi hoc khi den gio
void server_start(sqlite3 *db) {
    struct mg_mgr mgr;

    mg_mgr_init(&mgr);

    printf("[SERVER] Starting HTTP server at port 8000...\n");

    struct mg_connection *listener = mg_http_listen(
        &mgr,
        "http://0.0.0.0:8000",
        handle_request,
        db
    );

    if (listener == NULL) {
        printf("[SERVER] Failed to start HTTP server!\n");
        mg_mgr_free(&mgr);
        return;
    }

    for (;;) {
    mg_mgr_poll(&mgr, 1000);

    process_scheduled_sessions(db);
    process_attendance_deadlines(db);
    process_session_closures(db);
}

    mg_mgr_free(&mgr);
}