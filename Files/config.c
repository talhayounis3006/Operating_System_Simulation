#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"

Config parse_args(int argc, char *argv[]) {
    Config cfg;
    cfg.num_stress_students = DEFAULT_STRESS_STUDENTS;
    cfg.run_mandatory        = 1;
    cfg.run_stress           = 1;
    cfg.verbose              = 0;
    cfg.auto_test_mode       = 0;
    cfg.auto_stress_mode     = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            exit(0);
        } else if (strcmp(argv[i], "--test") == 0) {
            cfg.auto_test_mode  = 1;
            cfg.run_mandatory   = 1;
            cfg.run_stress      = 0;
        } else if (strcmp(argv[i], "--stress") == 0) {
            cfg.auto_stress_mode = 1;
            cfg.run_mandatory    = 0;
            cfg.run_stress       = 1;
        } else if (strcmp(argv[i], "-m") == 0) {
            cfg.run_mandatory = 1;
            cfg.run_stress    = 0;
        } else if (strcmp(argv[i], "-s") == 0) {
            cfg.run_mandatory = 0;
            cfg.run_stress    = 1;
        } else if (strcmp(argv[i], "-v") == 0) {
            cfg.verbose = 1;
        } else if (strcmp(argv[i], "-n") == 0) {
            if (i + 1 < argc) {
                int n = atoi(argv[++i]);
                if (n < MIN_STUDENTS_ALLOWED || n > MAX_STUDENTS_ALLOWED) {
                    fprintf(stderr, "Error: -n must be %d-%d\n",
                            MIN_STUDENTS_ALLOWED, MAX_STUDENTS_ALLOWED);
                    exit(1);
                }
                cfg.num_stress_students = n;
            } else {
                fprintf(stderr, "Error: -n requires a value\n");
                exit(1);
            }
        } else {
            fprintf(stderr, "Unknown argument: %s  (use -h for help)\n", argv[i]);
            exit(1);
        }
    }
    return cfg;
}

void print_usage(const char *program_name) {
    printf("Usage: %s [options]\n", program_name);
    printf("  -n <N>     Number of students for stress scenario (%d-%d)\n",
           MIN_STUDENTS_ALLOWED, MAX_STUDENTS_ALLOWED);
    printf("  -m         Run mandatory scenario only\n");
    printf("  -s         Run stress scenario only\n");
    printf("  -v         Verbose mode\n");
    printf("  --test     Run mandatory auto-test and exit\n");
    printf("  --stress   Run stress auto-test and exit\n");
    printf("  -h         Print this help\n");
}
