#ifndef COURSE_H
#define COURSE_H

#include <pthread.h>
#include <semaphore.h>

#define MAX_COURSES   10
#define MAX_NAME_LEN  64

typedef struct {
    int             course_id;
    char            course_name[MAX_NAME_LEN];
    int             total_seats;
    int             available_seats;
    int             successful_registrations;
    int             failed_registrations;
    sem_t           seat_semaphore;
    pthread_mutex_t meta_mutex;
} Course;

extern Course courses[MAX_COURSES];
extern int    num_courses;

void init_courses(int use_mandatory_seats);
int  enroll_student(int course_id, int student_id, int priority);
void print_course_summary(void);
void destroy_courses(void);

#endif /* COURSE_H */
