#ifndef TELEMETRY_H
#define TELEMETRY_H

#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <locale.h>

#define COMP 3
#define MAX_T 100
#define SIZE 101
#define K_DEFAULT 3
#define L_LIMIT 2.0
#define D_NORM 25.0
#define LINE_SIZE 1024
#define JOURNAL "incidents.log"

/* Направление тренда */
enum {
    TREND_NONE,
    TREND_UP,
    TREND_DOWN,
    TREND_FLAT
};

/* Коды ошибок */
enum {
    OK,
    ERR_OPEN,
    ERR_EMPTY,
    ERR_FORMAT,
    ERR_NAME,
    ERR_TIME,
    ERR_VALUE,
    ERR_DOUBLE
};

/* Временные ряды исходных данных */
typedef struct {
    double x[COMP][SIZE];
    int has[COMP][SIZE];
    int n;
    int count;
} Series;

/* Инцидент (Вариант 15) */
typedef struct {
    int time;
    int type;
    int count;
} Incident;

/* Результаты расчётов */
typedef struct {
    double q[COMP][SIZE];
    double norm[COMP][SIZE];
    int ok[COMP][SIZE];
    int state[COMP][SIZE];
    Incident incidents[SIZE];
    int peaks[COMP][SIZE];
    int peak_count[COMP];
} Results;

/* Период роста или снижения */
typedef struct {
    int start;
    int end;
} Period;

/* Ввод, чтение файла и разбор данных */
int input_int(void);
int find_comp(char *name, char *names[]);
int parse_line(const char *line, char *names[], Series *s);
int read_file(char *filename, char *names[], Series *s);
void print_error(int code);

/* Расчёт показателей и инцидентов */
double calc_q(double x_cur, double x_prev);
double calc_norm(double x_cur, double x_prev);
int check_state(double q[], int ok[], int i, int n);
Incident check_incident(int time, int state[]);
void analyze(Series *s, int k, Results *r);

/* Анализ динамики */
int calc_trend(double x[], int has[], int n);
Period find_longest_period(double x[], int has[], int n, int sign);
int find_peaks(double x[], int has[], int n, int peaks[]);

/* Статистический анализ */
int collect(double v[], int has[], int from, int to, double out[]);
double calc_mean(double a[], int n);
double calc_min(double a[], int n);
double calc_max(double a[], int n);
double calc_range(double a[], int n);
int calc_coefficient_of_variation(double a[], int n, double *cv);
int compare_interval_parts(double v[], int has[], int n,
                           double *first, double *second);
int compare_components(Series *s);

/* Вывод и запись журнала */
void print_indicators(Series *s, Results *r, char *names[]);
void print_incidents(Series *s, Results *r, char *names[]);
void print_dynamics(Series *s, Results *r, char *names[]);
void print_stats_row(const char *title, double v[], int has[], int n);
void print_statistics(Series *s, Results *r, char *names[]);
int save_journal(const char *filename, Results *r, int n);
void run_analysis(Series *s, int k, char *names[]);

#endif
