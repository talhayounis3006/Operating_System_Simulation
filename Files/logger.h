#ifndef LOGGER_H
#define LOGGER_H

#define LOG_FILE_PATH "registration.log"

void init_logger(void);
void set_logger_color(int enabled);
void set_logger_student_counts(long total, long high, long norm);
void log_event(int student_id, int course_id, int priority, const char *result);
void print_statistics(void);
void reset_statistics(void);
void destroy_logger(void);

#endif /* LOGGER_H */
