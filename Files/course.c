#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "course.h"
#include "logger.h"

/* ── Globals ─────────────────────────────────────────────────────────── */
Course courses[MAX_COURSES];
int    num_courses = 0;

/* ── init_courses ─────────────────────────────────────────────────────── */
void init_courses(int use_mandatory_seats) {
    if (use_mandatory_seats) {
        /* Mandatory scenario: exactly 3 courses, fixed seats */
        num_courses = 3;

        courses[0].course_id    = 1;
        snprintf(courses[0].course_name, MAX_NAME_LEN, "CS101");
        courses[0].total_seats  = 2;

        courses[1].course_id    = 2;
        snprintf(courses[1].course_name, MAX_NAME_LEN, "CS102");
        courses[1].total_seats  = 1;

        courses[2].course_id    = 3;
        snprintf(courses[2].course_name, MAX_NAME_LEN, "CS103");
        courses[2].total_seats  = 3;

    } else {
        /* Stress scenario: 8 courses, larger seat counts */
        num_courses = 8;

        const char *names[] = {
            "CS101","CS102","CS103","CS201",
            "CS202","CS301","CS302","CS401"
        };
        int seats[] = { 20, 15, 25, 18, 12, 30, 10, 20 };

        for (int i = 0; i < num_courses; i++) {
            courses[i].course_id = i + 1;
            snprintf(courses[i].course_name, MAX_NAME_LEN, "%s", names[i]);
            courses[i].total_seats = seats[i];
        }
    }

    for (int i = 0; i < num_courses; i++) {
        courses[i].available_seats          = courses[i].total_seats;
        courses[i].successful_registrations = 0;
        courses[i].failed_registrations     = 0;

        if (sem_init(&courses[i].seat_semaphore, 0,
                     (unsigned int)courses[i].total_seats) != 0) {
            perror("sem_init");
            exit(1);
        }
        if (pthread_mutex_init(&courses[i].meta_mutex, NULL) != 0) {
            perror("pthread_mutex_init");
            exit(1);
        }
    }
}

/* ── enroll_student ───────────────────────────────────────────────────── */
int enroll_student(int course_id, int student_id, int priority) {
    if (course_id < 1 || course_id > num_courses)
        return -1;

    Course *c = &courses[course_id - 1];

    /* Try to claim a seat atomically */
    if (sem_trywait(&c->seat_semaphore) != 0) {
        /* No seat available */
        pthread_mutex_lock(&c->meta_mutex);
        c->failed_registrations++;
        pthread_mutex_unlock(&c->meta_mutex);

        log_event(student_id, course_id, priority, "FAILED - No Seats");
        return 0;
    }

    /* Seat claimed — update metadata */
    pthread_mutex_lock(&c->meta_mutex);
    c->available_seats--;
    c->successful_registrations++;
    pthread_mutex_unlock(&c->meta_mutex);

    log_event(student_id, course_id, priority, "SUCCESS");
    return 1;
}

/* ── print_course_summary ─────────────────────────────────────────────── */
void print_course_summary(void) {
    /* ANSI helpers */
    const char *B  = "\033[1m";
    const char *R  = "\033[0m";
    const char *DG = "\033[38;5;240m";   /* dim grey for borders */
    const char *G  = "\033[1;32m";
    const char *RD = "\033[1;31m";

    int total_cap  = 0, total_reg = 0, total_avail = 0;
    for (int i = 0; i < num_courses; i++) {
        total_cap   += courses[i].total_seats;
        total_reg   += courses[i].successful_registrations;
        total_avail += courses[i].available_seats;
    }

    /* ── Header ────────────────────────────────────────────────────── */
    printf("\n");
    printf("%s  +------------------------------------------------------------------+%s\n", DG, R);
    printf("  |%s             FINAL REGISTRATION SUMMARY                          %s|\n", B, R);
    printf("%s  +------------------------------------------------------------------+%s\n", DG, R);
    printf("  %s%-4s | %-30s | %5s | %10s | %4s | %s%s\n",
           B, "ID", "Course Name", "Total", "Registered", "Left", "Fill%", R);
    printf("%s  +------------------------------------------------------------------+%s\n", DG, R);

    for (int i = 0; i < num_courses; i++) {
        Course *c = &courses[i];
        double  fill = c->total_seats > 0
                       ? 100.0 * c->successful_registrations / c->total_seats
                       : 0.0;
        int is_full = (c->available_seats == 0);

        printf("  %-4d | %-30s | %5d | %s%10d%s | %4d | %s%.0f%%%s\n",
               c->course_id,
               c->course_name,
               c->total_seats,
               is_full ? G : "",
               c->successful_registrations,
               is_full ? R : "",
               c->available_seats,
               is_full ? G : RD,
               fill,
               R);
    }

    printf("%s  +------------------------------------------------------------------+%s\n", DG, R);
    printf("  TOTALS: Capacity=%d      Registered=%d      Available=%d\n",
           total_cap, total_reg, total_avail);
    printf("%s  +------------------------------------------------------------------+%s\n", DG, R);
}

/* ── destroy_courses ──────────────────────────────────────────────────── */
void destroy_courses(void) {
    for (int i = 0; i < num_courses; i++) {
        sem_destroy(&courses[i].seat_semaphore);
        pthread_mutex_destroy(&courses[i].meta_mutex);
    }
}
