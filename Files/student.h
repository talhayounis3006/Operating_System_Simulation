#ifndef STUDENT_H
#define STUDENT_H

#include <pthread.h>

#define MAX_STUDENTS          200
#define MAX_COURSES_PER_STUDENT 5
#define PRIORITY_LOW          0
#define PRIORITY_NORMAL       1
#define PRIORITY_HIGH         2
#define AGING_THRESHOLD       2

typedef struct {
    int student_id;
    int priority;
    int effective_priority;
    int failed_attempts;
    int requested_courses[MAX_COURSES_PER_STUDENT];
    int successful_courses[MAX_COURSES_PER_STUDENT];
    int num_requests;
    int successful_count;
    int enrolled_count;
    int fail_count;
} StudentRequest;

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t  cond;
    int             flag;
    int             ready_count;
} StartGate;

typedef struct {
    StudentRequest *req;
    StartGate      *gate;
} ThreadArg;

void *student_thread_func(void *arg);

#endif /* STUDENT_H */
