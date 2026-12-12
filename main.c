/*
 * Контроль облачной инфраструктуры, вариант 15.
 * Компоненты LOG, QUE, TLS. Q[i] = ln X[i] - ln X[i-k].
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#define COMP 3
#define MAX_T 100
#define SIZE (MAX_T + 1)
#define K_DEFAULT 3
#define L_LIMIT 2.0
#define D_NORM 25.0
#define EPS 1e-9
#define LINE_SIZE 1024
#define NAME_SIZE 16
#define PERCENT 100.0
#define JOURNAL "incidents.log"
#define BOM "\xEF\xBB\xBF"

enum { TREND_NONE, TREND_UP, TREND_DOWN, TREND_FLAT };

enum { OK, ERR_OPEN, ERR_READ, ERR_EMPTY, ERR_LONG, ERR_FORMAT,
       ERR_NAME, ERR_TIME, ERR_VALUE, ERR_DOUBLE };

typedef struct {
    double x[COMP][SIZE];
    int has[COMP][SIZE];
    int n;
    int count;
} Series;

typedef struct { int time; int type; int count; } Incident;

typedef struct {
    double q[COMP][SIZE];
    double norm[COMP][SIZE];
    int ok[COMP][SIZE];
    int state[COMP][SIZE];
    Incident incidents[SIZE];
    int peaks[COMP][SIZE];
    int peak_count[COMP];
} Results;

typedef struct { int start; int end; } Period;

int find_comp(const char *name, const char *names[]);
const char *skip_spaces(const char *s);
int parse_line(const char *line, const char *names[], Series *s, int *record);
int read_file(const char *filename, const char *names[], Series *s,
              int *line_no, int *record);
const char *error_text(int code);
double calc_q(double x_cur, double x_prev);
double calc_norm(double x_cur, double x_prev);
int check_state(const double q[], const int ok[], int i, int n);
Incident check_incident(int time, const int state[]);
void analyze(const Series *s, int k, Results *r);
Period find_longest_period(const double x[], const int has[], int n, int sign);
int find_peaks(const double x[], const int has[], int n, int peaks[]);
int calc_trend(const double x[], const int has[], int n);
int collect(const double v[], const int has[], int from, int to, double out[]);
double calc_mean(const double a[], int n);
double calc_min(const double a[], int n);
double calc_max(const double a[], int n);
double calc_range(const double a[], int n);
int calc_coefficient_of_variation(const double a[], int n, double *cv);
int compare_interval_parts(const double v[], const int has[], int n,
                           double *first, double *second);
int compare_components(const Series *s);
void print_indicators(const Series *s, const Results *r, const char *names[]);
void print_incidents(const Series *s, const Results *r, const char *names[]);
void print_dynamics(const Series *s, const Results *r, const char *names[]);
void print_stats_row(const char *title, const double v[], const int has[], int n);
void print_statistics(const Series *s, const Results *r, const char *names[]);
int save_journal(const char *filename, const Results *r, int n);
void run_analysis(const Series *s, int k, const char *names[]);
int read_text(char *buf, int size);
int read_number(void);

/* Меню программы */
int main(void)
{
    const char *names[COMP] = { "LOG", "QUE", "TLS" };
    const char *test_line =
        "LOG;1;45.5;LOG;3;46.5;QUE;5;53.0;QUE;1;55.6;TLS;5;30.9;LOG;5;52.9;"
        "QUE;3;57.0;QUE;2;53.6;TLS;3;32.4;TLS;1;33.9;LOG;4;47.0;TLS;4;31.6;"
        "LOG;2;46.0";
    char filename[LINE_SIZE];
    int k = K_DEFAULT;
    int choice, value, code, line_no, record;

    printf("Программа анализа телеметрии облачной инфраструктуры\n");
    printf("Q[i] = ln X[i] - ln X[i-k]\n");

    do {
        printf("\n1 - тестовая строка из задания\n");
        printf("2 - данные из файла\n");
        printf("3 - изменить k (сейчас %d)\n", k);
        printf("0 - выход\n");
        printf("Ваш выбор: ");
        choice = read_number();

        if (choice == 1) {
            Series s = { 0 };
            record = 0;
            code = parse_line(test_line, names, &s, &record);
            if (code == OK) {
                run_analysis(&s, k, names);
            } else {
                printf("Ошибка в записи %d: %s\n", record, error_text(code));
            }
        } else if (choice == 2) {
            Series s = { 0 };
            printf("Имя файла: ");
            if (!read_text(filename, sizeof(filename))) {
                break;
            }
            code = read_file(filename, names, &s, &line_no, &record);
            if (code == OK) {
                run_analysis(&s, k, names);
            } else if (code == ERR_LONG) {
                printf("Ошибка в строке %d: %s (не более %d байт)\n",
                       line_no, error_text(code), LINE_SIZE - 2);
            } else if (code == ERR_OPEN || code == ERR_READ || code == ERR_EMPTY) {
                printf("Ошибка: %s\n", error_text(code));
            } else {
                printf("Ошибка в строке %d, записи %d: %s\n",
                       line_no, record, error_text(code));
            }
        } else if (choice == 3) {
            printf("Новое k (1..%d): ", MAX_T - 1);
            value = read_number();
            if (value >= 1 && value < MAX_T) {
                k = value;
            } else {
                printf("Недопустимое значение k\n");
            }
        } else if (choice != 0) {
            printf("Нет такого пункта меню\n");
        }
    } while (choice != 0);

    return 0;
}

/* Индекс компонента по коду или -1 */
int find_comp(const char *name, const char *names[])
{
    int c;

    for (c = 0; c < COMP; c++) {
        if (strcmp(name, names[c]) == 0) {
            return c;
        }
    }
    return -1;
}

/* Пропуск пробелов и переводов строк */
const char *skip_spaces(const char *s)
{
    while (isspace((unsigned char)*s)) {
        s++;
    }
    return s;
}

/* Разбор и проверка записей одной строки */
int parse_line(const char *line, const char *names[], Series *s, int *record)
{
    char name[NAME_SIZE];
    long t;
    int c, used;
    double value;

    line = skip_spaces(line);
    while (*line != '\0') {
        (*record)++;
        if (sscanf(line, "%15[^;];%ld;%lf%n", name, &t, &value, &used) != 3) {
            return ERR_FORMAT;
        }
        line = skip_spaces(line + used);
        if (*line == ';') {
            line = skip_spaces(line + 1);
        } else if (*line != '\0') {
            return ERR_FORMAT;
        }

        c = find_comp(name, names);
        if (c < 0) {
            return ERR_NAME;
        }
        if (t < 1 || t > MAX_T) {
            return ERR_TIME;
        }
        if (!isfinite(value) || value <= 0) {
            return ERR_VALUE;
        }
        if (s->has[c][t]) {
            return ERR_DOUBLE;
        }
        s->x[c][t] = value;
        s->has[c][t] = 1;
        s->count++;
        if (t > s->n) {
            s->n = t;
        }
    }
    return OK;
}

/* Чтение всех строк файла */
int read_file(const char *filename, const char *names[], Series *s,
              int *line_no, int *record)
{
    char buf[LINE_SIZE];
    const char *start;
    FILE *f;
    int code = OK;

    *line_no = 0;
    *record = 0;
    f = fopen(filename, "r");
    if (f == NULL) {
        return ERR_OPEN;
    }
    while (code == OK && fgets(buf, sizeof(buf), f) != NULL) {
        (*line_no)++;
        *record = 0;
        if (strchr(buf, '\n') == NULL && !feof(f)) {
            code = ERR_LONG;
        } else {
            start = buf;
            if (*line_no == 1 && strncmp(start, BOM, strlen(BOM)) == 0) {
                start += strlen(BOM);
            }
            code = parse_line(start, names, s, record);
        }
    }
    if (code == OK && ferror(f)) {
        code = ERR_READ;
    }
    fclose(f);
    if (code == OK && s->count == 0) {
        code = ERR_EMPTY;
    }
    return code;
}

/* Текст ошибки по коду */
const char *error_text(int code)
{
    switch (code) {
    case ERR_OPEN:   return "не удалось открыть файл";
    case ERR_READ:   return "ошибка чтения файла";
    case ERR_EMPTY:  return "в файле нет данных";
    case ERR_LONG:   return "слишком длинная строка";
    case ERR_FORMAT: return "неверный формат, нужно компонент;время;значение";
    case ERR_NAME:   return "неизвестный код компонента";
    case ERR_TIME:   return "номер отсчёта вне диапазона";
    case ERR_VALUE:  return "значение должно быть числом больше нуля";
    case ERR_DOUBLE: return "повторное измерение на одном отсчёте";
    default:         return "нет ошибки";
    }
}

/* Логарифмическое изменение */
double calc_q(double x_cur, double x_prev)
{
    return log(x_cur) - log(x_prev);
}

/* Нормированный прирост */
double calc_norm(double x_cur, double x_prev)
{
    return (x_cur - x_prev) / D_NORM;
}

/* 1, если Q[i] больше обоих соседей */
int check_state(const double q[], const int ok[], int i, int n)
{
    if (i < 2 || i > n - 1) {
        return 0;
    }
    if (!ok[i - 1] || !ok[i] || !ok[i + 1]) {
        return 0;
    }
    return q[i] > q[i - 1] && q[i] > q[i + 1];
}

/* Инцидент: есть хотя бы одна аномалия */
Incident check_incident(int time, const int state[])
{
    Incident inc;
    int c;

    inc.time = time;
    inc.count = 0;
    for (c = 0; c < COMP; c++) {
        inc.count += state[c];
    }
    inc.type = (inc.count > 0);
    return inc;
}

/* Заполнение массивов результатов */
void analyze(const Series *s, int k, Results *r)
{
    int c, i;
    int state[COMP];

    for (c = 0; c < COMP; c++) {
        for (i = k + 1; i <= s->n; i++) {
            if (s->has[c][i] && s->has[c][i - k]) {
                r->q[c][i] = calc_q(s->x[c][i], s->x[c][i - k]);
                r->norm[c][i] = calc_norm(s->x[c][i], s->x[c][i - k]);
                r->ok[c][i] = 1;
            }
        }
    }
    for (i = 1; i <= s->n; i++) {
        for (c = 0; c < COMP; c++) {
            r->state[c][i] = check_state(r->q[c], r->ok[c], i, s->n);
            state[c] = r->state[c][i];
        }
        r->incidents[i] = check_incident(i, state);
    }
    for (c = 0; c < COMP; c++) {
        r->peak_count[c] = find_peaks(s->x[c], s->has[c], s->n, r->peaks[c]);
    }
}

/* Самый длинный рост (sign = 1) или снижение (sign = -1) */
Period find_longest_period(const double x[], const int has[], int n, int sign)
{
    Period best = { 0, 0 };
    int i;
    int start = 0;

    for (i = 2; i <= n; i++) {
        if (has[i - 1] && has[i] && sign * (x[i] - x[i - 1]) > EPS) {
            if (start == 0) {
                start = i - 1;
            }
            if (best.start == 0 || i - start > best.end - best.start) {
                best.start = start;
                best.end = i;
            }
        } else {
            start = 0;
        }
    }
    return best;
}

/* Локальные пики ряда, возвращает их число */
int find_peaks(const double x[], const int has[], int n, int peaks[])
{
    int i;
    int count = 0;

    for (i = 2; i < n; i++) {
        if (has[i - 1] && has[i] && has[i + 1]
            && x[i] > x[i - 1] && x[i] > x[i + 1]) {
            peaks[count++] = i;
        }
    }
    return count;
}

/* Тренд по первому и последнему значению */
int calc_trend(const double x[], const int has[], int n)
{
    double a[SIZE];
    int count = collect(x, has, 1, n, a);

    if (count < 2) {
        return TREND_NONE;
    }
    if (a[count - 1] - a[0] > EPS) {
        return TREND_UP;
    }
    if (a[0] - a[count - 1] > EPS) {
        return TREND_DOWN;
    }
    return TREND_FLAT;
}

/* Копирует имеющиеся значения в out, возвращает их число */
int collect(const double v[], const int has[], int from, int to, double out[])
{
    int i;
    int count = 0;

    for (i = from; i <= to; i++) {
        if (has[i]) {
            out[count++] = v[i];
        }
    }
    return count;
}

/* Среднее, для пустого массива 0 */
double calc_mean(const double a[], int n)
{
    int i;
    double sum = 0;

    if (n <= 0) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        sum += a[i];
    }
    return sum / n;
}

/* Минимум, для пустого массива 0 */
double calc_min(const double a[], int n)
{
    int i;
    double min;

    if (n <= 0) {
        return 0;
    }
    min = a[0];
    for (i = 1; i < n; i++) {
        if (a[i] < min) {
            min = a[i];
        }
    }
    return min;
}

/* Максимум, для пустого массива 0 */
double calc_max(const double a[], int n)
{
    int i;
    double max;

    if (n <= 0) {
        return 0;
    }
    max = a[0];
    for (i = 1; i < n; i++) {
        if (a[i] > max) {
            max = a[i];
        }
    }
    return max;
}

/* Размах */
double calc_range(const double a[], int n)
{
    return calc_max(a, n) - calc_min(a, n);
}

/* Коэффициент вариации, %; 0 - вычислить нельзя */
int calc_coefficient_of_variation(const double a[], int n, double *cv)
{
    int i;
    double mean, sum = 0;

    if (n < 2) {
        return 0;
    }
    mean = calc_mean(a, n);
    if (fabs(mean) < EPS) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        sum += (a[i] - mean) * (a[i] - mean);
    }
    *cv = sqrt(sum / n) / fabs(mean) * PERCENT;
    return 1;
}

/* Средние двух половин интервала; 0 - сравнить нельзя */
int compare_interval_parts(const double v[], const int has[], int n,
                           double *first, double *second)
{
    double a[SIZE], b[SIZE];
    int na, nb;

    na = collect(v, has, 1, n / 2, a);
    nb = collect(v, has, n / 2 + 1, n, b);
    if (na == 0 || nb == 0) {
        return 0;
    }
    *first = calc_mean(a, na);
    *second = calc_mean(b, nb);
    return 1;
}

/* Компонент с наибольшей вариацией X или -1 */
int compare_components(const Series *s)
{
    double a[SIZE];
    double cv, best_cv = 0;
    int c, count;
    int best = -1;

    for (c = 0; c < COMP; c++) {
        count = collect(s->x[c], s->has[c], 1, s->n, a);
        if (calc_coefficient_of_variation(a, count, &cv)
            && (best < 0 || cv > best_cv)) {
            best = c;
            best_cv = cv;
        }
    }
    return best;
}

/* Вывод Q и N */
void print_indicators(const Series *s, const Results *r, const char *names[])
{
    int c, i;

    printf("\nПроизводные показатели (n/a - вычислить нельзя)\n");
    printf("  t");
    for (c = 0; c < COMP; c++) {
        printf("      Q %s      N %s", names[c], names[c]);
    }
    printf("\n");
    for (i = 1; i <= s->n; i++) {
        printf("%3d", i);
        for (c = 0; c < COMP; c++) {
            if (r->ok[c][i]) {
                printf(" %10.5f %10.5f", r->q[c][i], r->norm[c][i]);
            } else {
                printf(" %10s %10s", "n/a", "n/a");
            }
        }
        printf("\n");
    }
    for (c = 0; c < COMP; c++) {
        for (i = 1; i <= s->n; i++) {
            if (r->ok[c][i] && fabs(r->norm[c][i]) > L_LIMIT) {
                printf("%s, t=%d: |N| больше L\n", names[c], i);
            }
        }
    }
}

/* Вывод состояний и инцидентов */
void print_incidents(const Series *s, const Results *r, const char *names[])
{
    int c, i;
    int total = 0, joint = 0;

    printf("\nСостояния компонентов и инциденты\n");
    for (i = 1; i <= s->n; i++) {
        const Incident *inc = &r->incidents[i];

        printf("t=%d:", i);
        for (c = 0; c < COMP; c++) {
            printf(" %s=%s", names[c], r->state[c][i] ? "АНОМАЛИЯ" : "НОРМА");
        }
        printf(" | Incident{time=%d, type=%d, count=%d}\n",
               inc->time, inc->type, inc->count);
        total += inc->type;
        if (inc->count > 1) {
            joint++;
        }
    }
    printf("Всего инцидентов: %d, совместных событий: %d\n", total, joint);
}

/* Вывод тренда, периодов и пиков */
void print_dynamics(const Series *s, const Results *r, const char *names[])
{
    Period up, down;
    int c, i, found;

    printf("\nАнализ динамики\n");
    for (c = 0; c < COMP; c++) {
        printf("%s:\n", names[c]);

        switch (calc_trend(s->x[c], s->has[c], s->n)) {
        case TREND_UP:   printf("  тренд: рост\n"); break;
        case TREND_DOWN: printf("  тренд: снижение\n"); break;
        case TREND_FLAT: printf("  тренд: без изменений\n"); break;
        default:         printf("  тренд: мало данных\n"); break;
        }

        up = find_longest_period(s->x[c], s->has[c], s->n, 1);
        down = find_longest_period(s->x[c], s->has[c], s->n, -1);
        if (up.start) {
            printf("  самый длинный рост: t=%d..%d\n", up.start, up.end);
        } else {
            printf("  периодов роста нет\n");
        }
        if (down.start) {
            printf("  самое длинное снижение: t=%d..%d\n", down.start, down.end);
        } else {
            printf("  периодов снижения нет\n");
        }

        printf("  пики X:");
        for (i = 0; i < r->peak_count[c]; i++) {
            printf(" t=%d", r->peaks[c][i]);
        }
        printf("%s\n", r->peak_count[c] ? "" : " нет");

        found = 0;
        printf("  пики Q (аномалии):");
        for (i = 1; i <= s->n; i++) {
            if (r->state[c][i]) {
                printf(" t=%d", i);
                found++;
            }
        }
        printf("%s\n", found ? "" : " нет");
    }
}

/* Вывод статистики одного ряда */
void print_stats_row(const char *title, const double v[], const int has[], int n)
{
    double a[SIZE];
    double cv, first, second;
    int count = collect(v, has, 1, n, a);

    printf("  %s: ", title);
    if (count == 0) {
        printf("нет данных\n");
        return;
    }
    printf("n=%d, среднее=%.5f, min=%.5f, max=%.5f, размах=%.5f, ",
           count, calc_mean(a, count), calc_min(a, count),
           calc_max(a, count), calc_range(a, count));
    if (calc_coefficient_of_variation(a, count, &cv)) {
        printf("КВ=%.2f%%\n", cv);
    } else {
        printf("КВ=n/a\n");
    }
    if (compare_interval_parts(v, has, n, &first, &second)) {
        printf("    половины интервала: %.5f -> %.5f, разность %.5f\n",
               first, second, second - first);
    } else {
        printf("    половины интервала: сравнить нельзя\n");
    }
}

/* Вывод статистики всех компонентов */
void print_statistics(const Series *s, const Results *r, const char *names[])
{
    int c, best;

    printf("\nСтатистика\n");
    for (c = 0; c < COMP; c++) {
        printf("%s\n", names[c]);
        print_stats_row("X", s->x[c], s->has[c], s->n);
        print_stats_row("Q", r->q[c], r->ok[c], s->n);
    }
    best = compare_components(s);
    if (best >= 0) {
        printf("Наибольший коэффициент вариации X: %s\n", names[best]);
    } else {
        printf("Компоненты сравнить нельзя: мало данных\n");
    }
}

/* Запись инцидентов в файл; 1 - успех */
int save_journal(const char *filename, const Results *r, int n)
{
    FILE *f;
    int i, good = 1;

    f = fopen(filename, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 1; i <= n; i++) {
        const Incident *inc = &r->incidents[i];

        if (inc->type
            && fprintf(f, "time=%d type=%d count=%d\n",
                       inc->time, inc->type, inc->count) < 0) {
            good = 0;
        }
    }
    if (fclose(f) != 0) {
        good = 0;
    }
    return good;
}

/* Расчёт, вывод и журнал */
void run_analysis(const Series *s, int k, const char *names[])
{
    Results r = { 0 };

    printf("\nЗаписей: %d, отсчётов: %d, k = %d\n", s->count, s->n, k);
    if (s->n <= k) {
        printf("Для k = %d недостаточно отсчётов, Q не вычисляется\n", k);
    }
    analyze(s, k, &r);
    print_indicators(s, &r, names);
    print_incidents(s, &r, names);
    print_dynamics(s, &r, names);
    print_statistics(s, &r, names);
    if (save_journal(JOURNAL, &r, s->n)) {
        printf("Журнал инцидентов сохранён в %s\n", JOURNAL);
    } else {
        printf("Не удалось записать журнал %s\n", JOURNAL);
    }
}

/* Строка с клавиатуры; 0 - конец ввода */
int read_text(char *buf, int size)
{
    if (fgets(buf, size, stdin) == NULL) {
        return 0;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

/* Число с клавиатуры; -1 - ошибка, 0 - конец ввода */
int read_number(void)
{
    char buf[LINE_SIZE];
    char *end;
    long value;

    if (!read_text(buf, sizeof(buf))) {
        return 0;
    }
    value = strtol(buf, &end, 10);
    if (end == buf || *end != '\0' || value < 0 || value > MAX_T) {
        return -1;
    }
    return (int)value;
}
