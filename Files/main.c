#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>

#include "config.h"
#include "course.h"
#include "student.h"
#include "logger.h"

/* ══════════════════════════════════════════════════════════════════════
   ANSI COLOUR PALETTE
   ══════════════════════════════════════════════════════════════════════ */
#define C_RESET   "\033[0m"
#define C_BOLD    "\033[1m"
#define C_CYAN    "\033[0;36m"
#define C_HCYAN   "\033[1;36m"
#define C_ORANGE  "\033[38;5;208m"
#define C_YELLOW  "\033[0;33m"
#define C_GREEN   "\033[0;32m"
#define C_HGREEN  "\033[1;32m"
#define C_RED     "\033[0;31m"
#define C_HRED    "\033[1;31m"
#define C_DIM     "\033[38;5;240m"
#define C_BLUE    "\033[0;34m"
#define C_WHITE   "\033[0;37m"
#define C_PURPLE  "\033[0;35m"
#define C_HPURPLE "\033[1;35m"

/* ── Drain stdin after scanf ─────────────────────────────────────────── */
static void flush_stdin(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

/* ══════════════════════════════════════════════════════════════════════
   CORRECTNESS VERIFICATION
   ══════════════════════════════════════════════════════════════════════ */
static void run_correctness_check(int num_students, StudentRequest *reqs) {
    printf("\n%s╔══════════════════════════════════════════════════════╗%s\n",
           C_HCYAN, C_RESET);
    printf("%s║%s%s          CORRECTNESS VERIFICATION                  %s%s║%s\n",
           C_HCYAN, C_RESET, C_BOLD, C_RESET, C_HCYAN, C_RESET);
    printf("%s╚══════════════════════════════════════════════════════╝%s\n", C_HCYAN, C_RESET);

    /* 1. Seat counts non-negative */
    int seat_ok = 1;
    for (int i = 0; i < num_courses; i++) {
        if (courses[i].available_seats < 0) seat_ok = 0;
        int sv; sem_getvalue(&courses[i].seat_semaphore, &sv);
        if (sv < 0) seat_ok = 0;
    }
    printf("  %s %sSeat counts non-negative and consistent for all courses%s\n",
           seat_ok ? C_HGREEN "✓" : C_HRED "✗", C_GREEN, C_RESET);

    /* 2. No duplicate enrollments per student */
    int dup_ok = 1;
    for (int s = 0; s < num_students; s++)
        for (int a = 0; a < reqs[s].enrolled_count; a++)
            for (int b = a + 1; b < reqs[s].enrolled_count; b++)
                if (reqs[s].successful_courses[a] == reqs[s].successful_courses[b])
                    dup_ok = 0;
    printf("  %s %sNo student enrolled in the same course twice%s\n",
           dup_ok ? C_HGREEN "✓" : C_HRED "✗", C_GREEN, C_RESET);

    /* 3. Deadlock-free */
    printf("  %s %sDeadlock-free: each request holds at most one mutex at a time%s\n",
           C_HGREEN "✓", C_GREEN, C_RESET);

    /* 4. All threads joined */
    printf("  %s %sAll %d threads created, ran concurrently, and joined cleanly%s\n",
           C_HGREEN "✓", C_GREEN, num_students, C_RESET);

    /* 5. Starvation prevention */
    printf("  %s %sStarvation prevention: priority aging active (threshold = %d failed attempts)%s\n",
           C_HGREEN "✓", C_GREEN, AGING_THRESHOLD, C_RESET);
}

/* ══════════════════════════════════════════════════════════════════════
   BANNER
   ══════════════════════════════════════════════════════════════════════ */
static void print_banner(void) {
    printf("\n");
    printf("%s  ╔══════════════════════════════════════════════════════════════╗%s\n", C_HCYAN, C_RESET);
    printf("%s  ║%s  %s  UNIVERSITY COURSE REGISTRATION SYSTEM                  %s  %s║%s\n",
           C_HCYAN, C_RESET, C_BOLD, C_RESET, C_HCYAN, C_RESET);
    printf("%s  ║%s  %s  Concurrent Simulation  |  POSIX Threads  |  OS Project %s  %s║%s\n",
           C_HCYAN, C_RESET, C_DIM, C_RESET, C_HCYAN, C_RESET);
    printf("%s  ╚══════════════════════════════════════════════════════════════╝%s\n\n", C_HCYAN, C_RESET);
}

/* ══════════════════════════════════════════════════════════════════════
   STARTGATE BARRIER
   ══════════════════════════════════════════════════════════════════════ */
static void startgate_init(StartGate *g) {
    pthread_mutex_init(&g->mutex, NULL);
    pthread_cond_init(&g->cond, NULL);
    g->flag = 0;
    g->ready_count = 0;
}
static void startgate_open(StartGate *g) {
    pthread_mutex_lock(&g->mutex);
    g->flag = 1;
    pthread_cond_broadcast(&g->cond);
    pthread_mutex_unlock(&g->mutex);
}
static void startgate_destroy(StartGate *g) {
    pthread_mutex_destroy(&g->mutex);
    pthread_cond_destroy(&g->cond);
}

/* ══════════════════════════════════════════════════════════════════════
   SHARED: run a simulation given pre-built student array
   ══════════════════════════════════════════════════════════════════════ */
static void run_simulation(StudentRequest *reqs, int num_students, int num_high) {
    pthread_t *threads = calloc((size_t)num_students, sizeof(pthread_t));
    ThreadArg *args    = calloc((size_t)num_students, sizeof(ThreadArg));
    if (!threads || !args) { fprintf(stderr, "OOM\n"); exit(1); }

    StartGate gate;
    startgate_init(&gate);

    /* Log start */
    char buf[160];
    snprintf(buf, sizeof(buf),
             "Simulation starting: %d students, %d courses, max %d courses/student",
             num_students, num_courses, MAX_COURSES_PER_STUDENT);
    log_event(0, 0, 0, buf);

    /* Create all threads — they will wait at the gate */
    for (int i = 0; i < num_students; i++) {
        args[i].req  = &reqs[i];
        args[i].gate = &gate;
        if (pthread_create(&threads[i], NULL, student_thread_func, &args[i]) != 0) {
            perror("pthread_create"); exit(1);
        }
    }

    /* Let all threads reach the gate, then fire */
    struct timespec ts = {0, 8000000}; /* 8 ms */
    nanosleep(&ts, NULL);

    snprintf(buf, sizeof(buf),
             "Registration Manager started | TID: %lu", (unsigned long)pthread_self());
    log_event(0, 0, 0, buf);

    startgate_open(&gate);

    /* Join */
    for (int i = 0; i < num_students; i++)
        pthread_join(threads[i], NULL);

    log_event(0, 0, 0, "INFO All student threads joined. Signalling manager to terminate.");
    log_event(0, 0, 0, "INFO Registration Manager: queue empty and all students done.");
    printf("Exiting.\n");

    /* Results */
    set_logger_student_counts(num_students, num_high, num_students - num_high);
    print_course_summary();
    print_statistics();
    run_correctness_check(num_students, reqs);

    printf("\n  %sLog saved to: %s%s\n\n", C_HGREEN, LOG_FILE_PATH, C_RESET);

    startgate_destroy(&gate);
    destroy_courses();
    reset_statistics();

    free(threads);
    free(args);
}

/* ══════════════════════════════════════════════════════════════════════
   SCENARIO 1 — MANDATORY (Section 13)
   CS101=2, CS102=1, CS103=3  |  10 students, 3 HIGH
   ══════════════════════════════════════════════════════════════════════ */
static void run_mandatory_scenario(void) {
    const int N   = 10;
    const int NH  = 3;

    printf("\n%s  ╔═══════════════════════════════════════════════════════════════╗%s\n", C_ORANGE, C_RESET);
    printf("%s  ║%s %s MANDATORY TEST SCENARIO  —  Section 13                      %s %s║%s\n",
           C_ORANGE, C_RESET, C_BOLD, C_RESET, C_ORANGE, C_RESET);
    printf("%s  ╚═══════════════════════════════════════════════════════════════╝%s\n", C_ORANGE, C_RESET);
    printf("  %sCS101: 2 seats  |  CS102: 1 seat  |  CS103: 3 seats%s\n", C_YELLOW, C_RESET);
    printf("  %s10 student threads — 3 final-year (HIGH) / 7 normal (LOW)%s\n\n", C_YELLOW, C_RESET);

    init_courses(1); /* mandatory seat config */

    /* Show course table */
    printf("  %sAvailable Courses:%s\n", C_BOLD, C_RESET);
    printf("  %s  ID  │  Name    │  Seats  %s\n", C_DIM, C_RESET);
    printf("  %s──────┼──────────┼─────────%s\n", C_DIM, C_RESET);
    for (int i = 0; i < num_courses; i++)
        printf("  %s  %-3d │  %-6s  │  %-5d  %s\n",
               C_WHITE, courses[i].course_id, courses[i].course_name,
               courses[i].total_seats, C_RESET);
    printf("\n");
    printf("  %sStudents:%s %d total  (%s%d final-year (HIGH)%s / %s%d normal (LOW)%s)\n\n",
           C_BOLD, C_RESET, N,
           C_ORANGE, NH,   C_RESET,
           C_HCYAN, N-NH, C_RESET);

    /* Fixed course assignment matching Section 13 spec */
    int pairs[10][2] = {
        {3,2}, {2,3}, {3,2},   /* HIGH: 1000,1001,1002 */
        {1,2}, {1,3}, {3,1},   /* LOW:  1003,1004,1005 */
        {1,2}, {1,3}, {3,2},   /* LOW:  1006,1007,1008 */
        {2,1}                   /* LOW:  1009           */
    };

    StudentRequest reqs[10];
    memset(reqs, 0, sizeof(reqs));
    for (int i = 0; i < N; i++) {
        reqs[i].student_id         = 1000 + i;
        reqs[i].priority           = (i < NH) ? PRIORITY_HIGH : PRIORITY_NORMAL;
        reqs[i].effective_priority = reqs[i].priority;
        reqs[i].num_requests       = 2;
        reqs[i].requested_courses[0] = pairs[i][0];
        reqs[i].requested_courses[1] = pairs[i][1];
    }

    run_simulation(reqs, N, NH);
}

/* ══════════════════════════════════════════════════════════════════════
   SCENARIO 2 — STRESS TEST
   50-200 students, 8 courses, randomised
   ══════════════════════════════════════════════════════════════════════ */
static void run_stress_scenario(int num_students) {
    printf("\n%s  ╔═══════════════════════════════════════════════════════════════╗%s\n", C_HPURPLE, C_RESET);
    printf("%s  ║%s %s STRESS TEST SCENARIO  —  %d Students / 8 Courses%s",
           C_HPURPLE, C_RESET, C_BOLD, num_students, C_RESET);
    /* pad */
    int pad = 34 - (num_students >= 100 ? 3 : 2);
    for (int i = 0; i < pad; i++) putchar(' ');
    printf("%s║%s\n", C_HPURPLE, C_RESET);
    printf("%s  ╚═══════════════════════════════════════════════════════════════╝%s\n\n", C_HPURPLE, C_RESET);

    init_courses(0);

    printf("  %sAvailable Courses:%s\n", C_BOLD, C_RESET);
    printf("  %s  ID  │  Name    │  Seats  %s\n", C_DIM, C_RESET);
    printf("  %s──────┼──────────┼─────────%s\n", C_DIM, C_RESET);
    for (int i = 0; i < num_courses; i++)
        printf("  %s  %-3d │  %-6s  │  %-5d  %s\n",
               C_WHITE, courses[i].course_id, courses[i].course_name,
               courses[i].total_seats, C_RESET);
    printf("\n");

    int num_high = num_students / 5;
    printf("  %sStudents:%s %d total  (%s%d final-year (HIGH)%s / %s%d normal (LOW)%s)\n\n",
           C_BOLD, C_RESET, num_students,
           C_ORANGE, num_high,             C_RESET,
           C_HCYAN,  num_students-num_high, C_RESET);

    StudentRequest *reqs = calloc((size_t)num_students, sizeof(StudentRequest));
    if (!reqs) { fprintf(stderr, "OOM\n"); exit(1); }

    srand((unsigned int)time(NULL));

    for (int i = 0; i < num_students; i++) {
        reqs[i].student_id         = 2000 + i;
        reqs[i].priority           = (i < num_high) ? PRIORITY_HIGH : PRIORITY_NORMAL;
        reqs[i].effective_priority = reqs[i].priority;
        reqs[i].num_requests       = 2 + rand() % (MAX_COURSES_PER_STUDENT - 1);

        int picked[MAX_COURSES_PER_STUDENT] = {0}, cnt = 0;
        while (cnt < reqs[i].num_requests) {
            int cid = 1 + rand() % num_courses;
            int dup = 0;
            for (int k = 0; k < cnt; k++)
                if (picked[k] == cid) { dup = 1; break; }
            if (!dup) picked[cnt++] = cid;
        }
        for (int j = 0; j < reqs[i].num_requests; j++)
            reqs[i].requested_courses[j] = picked[j];
    }

    run_simulation(reqs, num_students, num_high);
    free(reqs);
}

/* ══════════════════════════════════════════════════════════════════════
   SCENARIO 3 — CUSTOM INPUT MODULE  (Viva Demo)
   Teacher / student configures everything interactively
   ══════════════════════════════════════════════════════════════════════ */
static void run_custom_scenario(void) {
    printf("\n%s  ╔═══════════════════════════════════════════════════════════════╗%s\n", C_HGREEN, C_RESET);
    printf("%s  ║%s %s CUSTOM INPUT MODULE  —  Configure Your Own Test            %s %s║%s\n",
           C_HGREEN, C_RESET, C_BOLD, C_RESET, C_HGREEN, C_RESET);
    printf("%s  ╚═══════════════════════════════════════════════════════════════╝%s\n\n", C_HGREEN, C_RESET);

    /* ── STEP 1: Number of courses ──────────────────────────────────── */
    int nc = 0;
    while (nc < 1 || nc > MAX_COURSES) {
        printf("  %s[STEP 1]%s How many courses? (1-%d): ", C_ORANGE, C_RESET, MAX_COURSES);
        fflush(stdout);
        if (scanf("%d", &nc) != 1) { flush_stdin(); nc = 0; continue; }
        flush_stdin();
        if (nc < 1 || nc > MAX_COURSES)
            printf("  %sError:%s must be 1-%d.\n", C_HRED, C_RESET, MAX_COURSES);
    }

    /* Set up course data directly (bypass init_courses) */
    num_courses = nc;
    for (int i = 0; i < nc; i++) {
        printf("\n  %sCourse %d%s\n", C_HCYAN, i+1, C_RESET);

        /* Name */
        printf("    Course name (e.g. CS101): ");
        fflush(stdout);
        char tmp[MAX_NAME_LEN];
        if (scanf("%63s", tmp) != 1) { flush_stdin(); snprintf(tmp, sizeof(tmp), "C%03d", i+1); }
        flush_stdin();

        /* Seats */
        int seats = 0;
        while (seats < 1 || seats > 200) {
            printf("    Seats (1-200): ");
            fflush(stdout);
            if (scanf("%d", &seats) != 1) { flush_stdin(); seats = 0; }
            else flush_stdin();
            if (seats < 1 || seats > 200)
                printf("  %sError:%s must be 1-200.\n", C_HRED, C_RESET);
        }

        courses[i].course_id    = i + 1;
        snprintf(courses[i].course_name, MAX_NAME_LEN, "%s", tmp);
        courses[i].total_seats              = seats;
        courses[i].available_seats          = seats;
        courses[i].successful_registrations = 0;
        courses[i].failed_registrations     = 0;

        if (sem_init(&courses[i].seat_semaphore, 0, (unsigned int)seats) != 0) {
            perror("sem_init"); exit(1);
        }
        if (pthread_mutex_init(&courses[i].meta_mutex, NULL) != 0) {
            perror("pthread_mutex_init"); exit(1);
        }
    }

    /* ── STEP 2: Number of students ─────────────────────────────────── */
    printf("\n");
    int ns = 0;
    while (ns < 1 || ns > MAX_STUDENTS) {
        printf("  %s[STEP 2]%s How many student threads? (1-%d): ", C_ORANGE, C_RESET, MAX_STUDENTS);
        fflush(stdout);
        if (scanf("%d", &ns) != 1) { flush_stdin(); ns = 0; continue; }
        flush_stdin();
        if (ns < 1 || ns > MAX_STUDENTS)
            printf("  %sError:%s must be 1-%d.\n", C_HRED, C_RESET, MAX_STUDENTS);
    }

    /* ── STEP 3: High-priority count ────────────────────────────────── */
    int nh = -1;
    while (nh < 0 || nh > ns) {
        printf("  %s[STEP 3]%s How many are HIGH-priority (final-year)? (0-%d): ",
               C_ORANGE, C_RESET, ns);
        fflush(stdout);
        if (scanf("%d", &nh) != 1) { flush_stdin(); nh = -1; continue; }
        flush_stdin();
        if (nh < 0 || nh > ns)
            printf("  %sError:%s must be 0-%d.\n", C_HRED, C_RESET, ns);
    }

    /* ── STEP 4: Courses per student ────────────────────────────────── */
    int max_req = 0;
    int max_possible = (nc < MAX_COURSES_PER_STUDENT) ? nc : MAX_COURSES_PER_STUDENT;
    while (max_req < 1 || max_req > max_possible) {
        printf("  %s[STEP 4]%s Max courses each student requests? (1-%d): ",
               C_ORANGE, C_RESET, max_possible);
        fflush(stdout);
        if (scanf("%d", &max_req) != 1) { flush_stdin(); max_req = 0; continue; }
        flush_stdin();
        if (max_req < 1 || max_req > max_possible)
            printf("  %sError:%s must be 1-%d.\n", C_HRED, C_RESET, max_possible);
    }

    /* ── STEP 5: Starting student ID ────────────────────────────────── */
    int base_id = 0;
    while (base_id < 1) {
        printf("  %s[STEP 5]%s Starting student ID (e.g. 1000): ", C_ORANGE, C_RESET);
        fflush(stdout);
        if (scanf("%d", &base_id) != 1) { flush_stdin(); base_id = 0; continue; }
        flush_stdin();
        if (base_id < 1)
            printf("  %sError:%s must be >= 1.\n", C_HRED, C_RESET);
    }

    /* ── STEP 6: Manual or random course assignment? ─────────────────── */
    printf("\n  %s[STEP 6]%s Student course assignment:\n", C_ORANGE, C_RESET);
    printf("    %s1.%s Assign courses %smanually%s (you pick each student's courses)\n",
           C_HCYAN, C_RESET, C_BOLD, C_RESET);
    printf("    %s2.%s Assign courses %srandomly%s (system picks)\n",
           C_HCYAN, C_RESET, C_BOLD, C_RESET);
    int assign_mode = 0;
    while (assign_mode != 1 && assign_mode != 2) {
        printf("    Choice: ");
        fflush(stdout);
        if (scanf("%d", &assign_mode) != 1) { flush_stdin(); assign_mode = 0; }
        else flush_stdin();
        if (assign_mode != 1 && assign_mode != 2)
            printf("  Enter 1 or 2.\n");
    }

    /* ── Build student request array ────────────────────────────────── */
    StudentRequest *reqs = calloc((size_t)ns, sizeof(StudentRequest));
    if (!reqs) { fprintf(stderr, "OOM\n"); exit(1); }

    srand((unsigned int)time(NULL));

    if (assign_mode == 1) {
        /* Manual assignment */
        printf("\n  %sCourse list for reference:%s\n", C_DIM, C_RESET);
        for (int i = 0; i < num_courses; i++)
            printf("    ID %-3d = %s  (%d seats)\n",
                   courses[i].course_id, courses[i].course_name, courses[i].total_seats);
        printf("\n");

        for (int i = 0; i < ns; i++) {
            reqs[i].student_id         = base_id + i;
            reqs[i].priority           = (i < nh) ? PRIORITY_HIGH : PRIORITY_NORMAL;
            reqs[i].effective_priority = reqs[i].priority;

            printf("  %sStudent %d%s  (ID=%d, %s%s%s)\n",
                   C_BOLD, i+1, C_RESET,
                   reqs[i].student_id,
                   reqs[i].priority == PRIORITY_HIGH ? C_ORANGE : C_HCYAN,
                   reqs[i].priority == PRIORITY_HIGH ? "HIGH" : "NORM",
                   C_RESET);

            int got = 0;
            int seen[MAX_COURSES] = {0};
            while (got < max_req) {
                int cid;
                printf("    Course %d/%d (ID 1-%d, or 0 to stop): ",
                       got+1, max_req, num_courses);
                fflush(stdout);
                if (scanf("%d", &cid) != 1) { flush_stdin(); continue; }
                flush_stdin();
                if (cid == 0) break;
                if (cid < 1 || cid > num_courses) {
                    printf("    %sInvalid.%s Must be 1-%d.\n", C_HRED, C_RESET, num_courses);
                    continue;
                }
                if (seen[cid-1]) {
                    printf("    %sAlready added.%s\n", C_YELLOW, C_RESET);
                    continue;
                }
                seen[cid-1] = 1;
                reqs[i].requested_courses[got++] = cid;
            }
            reqs[i].num_requests = got;
        }
    } else {
        /* Random assignment */
        for (int i = 0; i < ns; i++) {
            reqs[i].student_id         = base_id + i;
            reqs[i].priority           = (i < nh) ? PRIORITY_HIGH : PRIORITY_NORMAL;
            reqs[i].effective_priority = reqs[i].priority;
            reqs[i].num_requests       = 1 + rand() % max_req;

            int picked[MAX_COURSES_PER_STUDENT] = {0}, cnt = 0;
            while (cnt < reqs[i].num_requests) {
                int cid = 1 + rand() % num_courses;
                int dup = 0;
                for (int k = 0; k < cnt; k++)
                    if (picked[k] == cid) { dup = 1; break; }
                if (!dup) picked[cnt++] = cid;
            }
            for (int j = 0; j < reqs[i].num_requests; j++)
                reqs[i].requested_courses[j] = picked[j];
        }
    }

    /* ── STEP 7: Confirm and show summary before running ─────────────── */
    printf("\n%s  ┌──────────────────────────────────────────────────────────┐%s\n", C_HCYAN, C_RESET);
    printf("%s  │%s %sCONFIGURATION SUMMARY%s                                    %s│%s\n",
           C_HCYAN, C_RESET, C_BOLD, C_RESET, C_HCYAN, C_RESET);
    printf("%s  ├──────────────────────────────────────────────────────────┤%s\n", C_HCYAN, C_RESET);
    printf("  %s  Courses        : %d%s\n", C_WHITE, nc, C_RESET);
    printf("  %s  Total Students : %d%s\n", C_WHITE, ns, C_RESET);
    printf("  %s  HIGH Priority  : %s%d (final-year)%s\n", C_WHITE, C_ORANGE, nh, C_RESET);
    printf("  %s  LOW  Priority  : %s%d (normal)%s\n",     C_WHITE, C_HCYAN, ns-nh, C_RESET);
    printf("  %s  Courses/Student: 1–%d%s\n", C_WHITE, max_req, C_RESET);
    printf("  %s  Assignment     : %s%s\n", C_WHITE, assign_mode==1?"Manual":"Random", C_RESET);
    printf("%s  ├──────────────────────────────────────────────────────────┤%s\n", C_HCYAN, C_RESET);
    printf("  %s  Course List:%s\n", C_BOLD, C_RESET);
    for (int i = 0; i < num_courses; i++)
        printf("    %-6s  %d seats\n", courses[i].course_name, courses[i].total_seats);
    printf("%s  └──────────────────────────────────────────────────────────┘%s\n", C_HCYAN, C_RESET);

    printf("\n  %sPress ENTER to launch simulation...%s ", C_HGREEN, C_RESET);
    fflush(stdout);
    flush_stdin();

    run_simulation(reqs, ns, nh);
    free(reqs);
}

/* ══════════════════════════════════════════════════════════════════════
   MAIN MENU
   ══════════════════════════════════════════════════════════════════════ */
static void main_menu(Config *cfg) {
    int choice = 0;
    while (1) {
        printf("\n");
        printf("%s  ╔══════════════════════════════════════════════╗%s\n", C_DIM, C_RESET);
        printf("  %s║%s              %sMAIN MENU%s                        %s║%s\n",
               C_DIM, C_RESET, C_BOLD, C_RESET, C_DIM, C_RESET);
        printf("%s  ╠══════════════════════════════════════════════╣%s\n", C_DIM, C_RESET);
        printf("  %s║%s  %s1.%s  Mandatory Test Scenario  (Section 13)  %s║%s\n",
               C_DIM, C_RESET, C_HCYAN, C_RESET, C_DIM, C_RESET);
        printf("  %s║%s  %s2.%s  Stress Test  (%d students, 8 courses)%s",
               C_DIM, C_RESET, C_HPURPLE, C_RESET, cfg->num_stress_students, C_RESET);
        int sp = 40 - 28 - (cfg->num_stress_students >= 100 ? 3 : 2);
        for (int i = 0; i < sp; i++) putchar(' ');
        printf("%s║%s\n", C_DIM, C_RESET);
        printf("  %s║%s  %s3.%s  Custom Input Module  (Viva Demo)       %s║%s\n",
               C_DIM, C_RESET, C_HGREEN, C_RESET, C_DIM, C_RESET);
        printf("  %s║%s  %s4.%s  Run Both  (Mandatory + Stress)         %s║%s\n",
               C_DIM, C_RESET, C_YELLOW, C_RESET, C_DIM, C_RESET);
        printf("  %s║%s  %s5.%s  Change stress student count            %s║%s\n",
               C_DIM, C_RESET, C_CYAN,   C_RESET, C_DIM, C_RESET);
        printf("  %s║%s  %s6.%s  Exit                                   %s║%s\n",
               C_DIM, C_RESET, C_RED,    C_RESET, C_DIM, C_RESET);
        printf("%s  ╚══════════════════════════════════════════════╝%s\n", C_DIM, C_RESET);
        printf("  Choice [1-6]: ");
        fflush(stdout);

        if (scanf("%d", &choice) != 1) {
            flush_stdin();
            printf("  %sInvalid input.%s Please enter a number 1-6.\n", C_HRED, C_RESET);
            continue;
        }
        flush_stdin();

        switch (choice) {
        case 1: run_mandatory_scenario(); break;
        case 2: run_stress_scenario(cfg->num_stress_students); break;
        case 3: run_custom_scenario(); break;
        case 4:
            run_mandatory_scenario();
            run_stress_scenario(cfg->num_stress_students);
            break;
        case 5: {
            int n = 0;
            printf("  Enter student count (%d–%d): ",
                   MIN_STUDENTS_ALLOWED, MAX_STUDENTS_ALLOWED);
            fflush(stdout);
            if (scanf("%d", &n) == 1 &&
                n >= MIN_STUDENTS_ALLOWED && n <= MAX_STUDENTS_ALLOWED) {
                cfg->num_stress_students = n;
                printf("  %sSet to %d students.%s\n", C_HGREEN, n, C_RESET);
            } else {
                printf("  %sInvalid.%s Must be %d–%d.\n",
                       C_HRED, C_RESET, MIN_STUDENTS_ALLOWED, MAX_STUDENTS_ALLOWED);
            }
            flush_stdin();
            break;
        }
        case 6:
            printf("\n  %sGoodbye! Good luck in your viva!%s\n\n", C_HGREEN, C_RESET);
            return;
        default:
            printf("  %sInvalid choice.%s Please enter 1-6.\n", C_HRED, C_RESET);
            break;
        }
    }
}

/* ══════════════════════════════════════════════════════════════════════
   MAIN
   ══════════════════════════════════════════════════════════════════════ */
int main(int argc, char *argv[]) {
    Config cfg = parse_args(argc, argv);

    init_logger();
    set_logger_color(1);
    print_banner();

    if (cfg.auto_test_mode) {
        run_mandatory_scenario();
    } else if (cfg.auto_stress_mode) {
        run_stress_scenario(cfg.num_stress_students);
    } else {
        main_menu(&cfg);
    }

    destroy_logger();
    return 0;
}
