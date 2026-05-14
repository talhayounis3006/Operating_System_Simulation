#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "student.h"
#include "course.h"
#include "logger.h"

/* ── Seen-course tracking (per-thread, no global state) ─────────────── */
static int already_enrolled(StudentRequest *req, int course_id) {
    for (int i = 0; i < req->enrolled_count; i++)
        if (req->successful_courses[i] == course_id)
            return 1;
    return 0;
}

/* ── student_thread_func ─────────────────────────────────────────────── */
void *student_thread_func(void *arg) {
    ThreadArg     *ta   = (ThreadArg *)arg;
    StudentRequest *req = ta->req;
    StartGate      *gate = ta->gate;

    /* ── Wait at start gate ──────────────────────────────────────────── */
    pthread_mutex_lock(&gate->mutex);
    gate->ready_count++;
    while (!gate->flag)
        pthread_cond_wait(&gate->cond, &gate->mutex);
    pthread_mutex_unlock(&gate->mutex);

    /* ── Process requested courses ───────────────────────────────────── */
    for (int i = 0; i < req->num_requests; i++) {
        int cid = req->requested_courses[i];

        /* Skip invalid course IDs */
        if (cid < 1 || cid > num_courses) {
            req->fail_count++;
            continue;
        }

        /* Skip duplicates */
        if (already_enrolled(req, cid)) {
            log_event(req->student_id, cid, req->effective_priority,
                      "SKIPPED - duplicate");
            continue;
        }

        /* Priority aging: if student failed too many times, bump priority */
        if (req->failed_attempts >= AGING_THRESHOLD &&
            req->effective_priority < PRIORITY_HIGH) {
            req->effective_priority++;
            char msg[64];
            snprintf(msg, sizeof(msg),
                     "INFO - Priority aged to %d for student %d",
                     req->effective_priority, req->student_id);
            log_event(req->student_id, 0, req->effective_priority, msg);
        }

        int result = enroll_student(cid, req->student_id, req->effective_priority);

        if (result == 1) {
            req->successful_courses[req->enrolled_count++] = cid;
            req->successful_count++;
        } else {
            req->fail_count++;
            req->failed_attempts++;
        }
    }

    return NULL;
}
