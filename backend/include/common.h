
#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>

/* Kich thuoc du lieu dung chung */
#define MAX_NAME_LENGTH 100
#define MAX_EMAIL_LENGTH 150
#define MAX_TOKEN_LENGTH 256
#define MAX_JSON_LENGTH 4096

/* Ma trang thai xu ly */
typedef enum {
    STATUS_SUCCESS = 0,
    STATUS_ERROR,
    STATUS_INVALID_INPUT,
    STATUS_UNAUTHORIZED,
    STATUS_FORBIDDEN,
    STATUS_NOT_FOUND,
    STATUS_DUPLICATE
} StatusCode;

/* Vai tro nguoi dung */
typedef enum {
    ROLE_STUDENT = 0,
    ROLE_TEACHER = 1
} UserRole;

/* Thong tin nguoi dung */
typedef struct {
    int id;
    char full_name[MAX_NAME_LENGTH];
    char email[MAX_EMAIL_LENGTH];
    UserRole role;
} User;

/* Ket qua API */
typedef struct {
    StatusCode status;
    char message[256];
    char data[MAX_JSON_LENGTH];
} ApiResponse;

#endif
