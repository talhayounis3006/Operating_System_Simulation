#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include "logger.h"
#include "course.h"
#include "student.h"

#define COL_RESET   "\033[0m"
#define COL_BOLD    "\033[1m"
#define COL_RED     "\033[0;31m"
#define COL_GREEN   "\033[0;32m"
#define COL_YELLOW  "\033[0;33m"
#define COL_CYAN    "\033[0;36m"
#define COL_ORANGE  "\033[38;5;208m"
#define COL_BLUE    "\033[0;34m"
#define COL_WHITE   "\033[0;37m"
#define COL_HRED    "\033[1;31m"
#define COL_HGREEN  "\033[1;32m"
#define COL_HCYAN   "\033[1;36m"
#define COL_DIM     "\033[38;5;240m"

static pthread_mutex_t logger_mutex = PTHREAD_MUTEX_INITIALIZER;
static FILE           *log_file     = NULL;
static int             color_on     = 1;

static long total_success = 0;
static long total_fail    = 0;
static long high_requests = 0;
static long high_success  = 0;
static long norm_requests = 0;
static long norm_success  = 0;

/* Exact student head-counts set by main */
static long g_total_students = 0;
static long g_high_students  = 0;
static long g_norm_students  = 0;

static void get_timestamp(char *buf, size_t sz) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm *tm_info = localtime(&ts.tv_sec);
    char base[32];
    strftime(base, sizeof(base), "%H:%M:%S", tm_info);
    snprintf(buf, sz, "%s.%03ld", base, ts.tv_nsec / 1000000L);
}

void init_logger(void) {
    log_file = fopen(LOG_FILE_PATH, "w");
    if (!log_file) { perror("fopen log file"); exit(1); }
}

void set_logger_color(int enabled) { color_on = enabled; }

void set_logger_student_counts(long total, long high, long norm) {
    g_total_students = total;
    g_high_students  = high;
    g_norm_students  = norm;
}

void log_event(int student_id, int course_id, int priority, const char *result) {
    char ts[32];
    get_timestamp(ts, sizeof(ts));

    int is_success = (strncmp(result, "SUCCESS", 7) == 0);
    int is_failed  = (strncmp(result, "FAILED",  6) == 0);
    int is_info    = (strncmp(result, "INFO",    4) == 0);

    const char *cname = "";
    if (course_id >= 1 && course_id <= num_courses)
        cname = courses[course_id - 1].course_name;

    int seats_left = -1;
    if (is_success && course_id >= 1 && course_id <= num_courses)
        seats_left = courses[course_id - 1].available_seats;

    pthread_mutex_lock(&logger_mutex);

    if (student_id > 0 && course_id > 0) {
        if (color_on) {
            printf("%s[%s]%s ", COL_CYAN, ts, COL_RESET);
            if (is_success) printf("%sSUCCESS%s ", COL_HGREEN, COL_RESET);
            else            printf("%sFAILED %s ", COL_HRED,   COL_RESET);

            printf("Student %-4d | %-6s", student_id, cname);
            int pad = 22 - (int)strlen(cname);
            for (int i = 0; i < pad; i++) putchar(' ');

            printf("| Prio: ");
            if (priority == PRIORITY_HIGH)
                printf("%sHIGH%s", COL_ORANGE, COL_RESET);
            else
                printf("%sNORM%s", COL_WHITE,  COL_RESET);

            if (is_success && seats_left >= 0)
                printf(" | Seats Left: %s%d%s", COL_HGREEN, seats_left, COL_RESET);
            else if (is_failed)
                printf(" | %sNo seats available%s", COL_RED, COL_RESET);
            printf("\n");
        } else {
            printf("[%s] %-7s Student %-4d | %-6s | Prio: %s%s\n",
                   ts,
                   is_success ? "SUCCESS" : "FAILED ",
                   student_id, cname,
                   priority == PRIORITY_HIGH ? "HIGH" : "NORM",
                   is_failed ? " | No seats available" : "");
        }
    } else {
        /* System INFO line */
        const char *msg = result;
        if (is_info && result[4] == ' ') msg = result + 5;
        else if (is_info) msg = result + 4;

        if (color_on)
            printf("%s[%s]%s %sINFO   %s %s\n", COL_CYAN, ts, COL_RESET, COL_BLUE, COL_RESET, msg);
        else
            printf("[%s] INFO    %s\n", ts, msg);
    }

    if (log_file) {
        if (student_id > 0 && course_id > 0) {
            fprintf(log_file, "[%s] %-7s  Student %-4d | %-6s | Prio: %s",
                    ts, is_success ? "SUCCESS" : "FAILED ",
                    student_id, cname,
                    priority == PRIORITY_HIGH ? "HIGH" : "NORM");
            if (is_success && seats_left >= 0)
                fprintf(log_file, " | Seats Left: %d", seats_left);
            else if (is_failed)
                fprintf(log_file, " | No seats available");
            fprintf(log_file, "\n");
        } else {
            fprintf(log_file, "[%s] %s\n", ts, result);
        }
        fflush(log_file);
    }

    if (student_id > 0 && course_id > 0) {
        if (priority == PRIORITY_HIGH) {
            high_requests++;
            if (is_success) high_success++;
        } else {
            norm_requests++;
            if (is_success) norm_success++;
        }
        if (is_success) total_success++;
        else if (is_failed) total_fail++;
    }

    pthread_mutex_unlock(&logger_mutex);
}

void print_statistics(void) {
    long total_req = total_success + total_fail;
    double rate = total_req > 0 ? (100.0 * total_success / total_req) : 0.0;

    const char *B  = color_on ? COL_BOLD   : "";
    const char *R  = color_on ? COL_RESET  : "";
    const char *G  = color_on ? COL_HGREEN : "";
    const char *RD = color_on ? COL_HRED   : "";
    const char *O  = color_on ? COL_ORANGE : "";
    const char *C  = color_on ? COL_HCYAN  : "";
    const char *DG = color_on ? COL_DIM    : "";

    long show_total = g_total_students > 0 ? g_total_students : (high_requests + norm_requests);
    long show_high  = g_high_students  > 0 ? g_high_students  : high_requests;
    long show_norm  = g_norm_students  > 0 ? g_norm_students  : norm_requests;

    printf("\n");
    printf("%s  +----------------------------------------------------+%s\n", DG, R);
    printf("  |%s        REGISTRATION STATISTICS                    %s|\n", B, R);
    printf("%s  +----------------------------------------------------+%s\n", DG, R);
    printf("  %-22s : %ld\n", "Total Students", show_total);
    printf("  %sFinal-Year (HIGH-PRI)%s : %s%ld%s\n", O, R, O, show_high, R);
    printf("  %-22s : %ld\n", "Normal   (LOW-PRI )", show_norm);
    printf("  %-22s : %ld\n", "Total Requests",  total_req);
    printf("  %sSuccessful%s             : %s%ld%s\n", G, R, G, total_success, R);
    printf("  %sFailed%s                 : %s%ld%s\n", RD, R, RD, total_fail,  R);
    printf("  %-22s : %.1f             %%\n", "Success Rate", rate);
    printf("%s  +----------------------------------------------------+%s\n", DG, R);

    printf("\n");
    printf("%s  +--------------------------------------------------------------+%s\n", DG, R);
    printf("  |%s                   PRIORITY ANALYSIS                        %s|\n", B, R);
    printf("%s  +--------------------------------------------------------------+%s\n", DG, R);

    double hr = high_requests > 0 ? 100.0 * high_success / high_requests : 0.0;
    double nr = norm_requests > 0 ? 100.0 * norm_success / norm_requests : 0.0;

    if (color_on) {
        printf("  %sFINAL-YEAR (HIGH)%s | Requests: %4ld | Success: %4ld | Rate: %.1f%%\n",
               O, R, high_requests, high_success, hr);
        printf("  %sNORMAL    (LOW )%s  | Requests: %4ld | Success: %4ld | Rate: %.1f%%\n",
               C, R, norm_requests, norm_success, nr);
    } else {
        printf("  FINAL-YEAR (HIGH) | Requests: %4ld | Success: %4ld | Rate: %.1f%%\n",
               high_requests, high_success, hr);
        printf("  NORMAL     (LOW ) | Requests: %4ld | Success: %4ld | Rate: %.1f%%\n",
               norm_requests, norm_success, nr);
    }
    printf("%s  +--------------------------------------------------------------+%s\n", DG, R);
}

void reset_statistics(void) {
    pthread_mutex_lock(&logger_mutex);
    total_success = total_fail = 0;
    high_requests = high_success = 0;
    norm_requests = norm_success = 0;
    g_total_students = g_high_students = g_norm_students = 0;
    pthread_mutex_unlock(&logger_mutex);
}

void destroy_logger(void) {
    if (log_file) { fclose(log_file); log_file = NULL; }
    pthread_mutex_destroy(&logger_mutex);
}
