#ifndef CONFIG_H
#define CONFIG_H

#define DEFAULT_STRESS_STUDENTS 50
#define MIN_STUDENTS_ALLOWED    50
#define MAX_STUDENTS_ALLOWED    200

typedef struct {
    int num_stress_students;
    int run_mandatory;
    int run_stress;
    int verbose;
    int auto_test_mode;
    int auto_stress_mode;
} Config;

Config parse_args(int argc, char *argv[]);
void   print_usage(const char *program_name);

#endif /* CONFIG_H */
