#include "telemetry.h"

int main(void)
{
    char *names[COMP] = { "LOG", "QUE", "TLS" };
    const char *test_line =
        "LOG;1;45.5;LOG;3;46.5;QUE;5;53.0;QUE;1;55.6;TLS;5;30.9;LOG;5;52.9;"
        "QUE;3;57.0;QUE;2;53.6;TLS;3;32.4;TLS;1;33.9;LOG;4;47.0;TLS;4;31.6;"
        "LOG;2;46.0";

    char filename[LINE_SIZE];
    int k = K_DEFAULT;
    int choice, new_k, code;

    setlocale(LC_ALL, "rus");
    setlocale(LC_NUMERIC, "C");

    printf("Программа мониторинга облачной инфраструктуры (вариант 15)\n");
    printf("Выполнила: Иванова Оксана Сергеевна, бОТИ-261\n");

    do {
        printf("\n1 - Тестовая строка из задания\n");
        printf("2 - Данные из файла\n");
        printf("3 - Изменить шаг k (сейчас %d)\n", k);
        printf("0 - Выход\n");
        printf("Выберите пункт: ");
        choice = input_int();

        switch (choice) {
        case 1: {
            Series s = { 0 };
            code = parse_line(test_line, names, &s);
            if (code == OK) {
                run_analysis(&s, k, names);
            } else {
                print_error(code);
            }
            break;
        }
        case 2: {
            Series s = { 0 };
            printf("Введите имя файла: ");
            if (fgets(filename, LINE_SIZE, stdin) == NULL) {
                choice = 0;
                break;
            }
            filename[strcspn(filename, "\r\n")] = '\0';

            code = read_file(filename, names, &s);
            if (code == OK) {
                run_analysis(&s, k, names);
            } else {
                print_error(code);
            }
            break;
        }
        case 3:
            printf("Введите новое k (от 1 до %d): ", MAX_T - 1);
            new_k = input_int();
            if (new_k >= 1 && new_k < MAX_T) {
                k = new_k;
                printf("Новое значение k = %d\n", k);
            } else {
                printf("Некорректное значение k\n");
            }
            break;
        case 0:
            printf("Выход из программы.\n");
            break;
        default:
            printf("Нет такого пункта меню.\n");
            break;
        }
    } while (choice != 0);

    return 0;
}

/* Ввод целого числа с клавиатуры (-1 при ошибке) */
int input_int(void)
{
    char buf[LINE_SIZE];
    char ch;
    int val;

    if (fgets(buf, LINE_SIZE, stdin) == NULL) {
        return 0;
    }
    if (sscanf(buf, "%d %c", &val, &ch) != 1) {
        return -1;
    }
    return val;
}

/* Поиск индекса компонента (0 - LOG, 1 - QUE, 2 - TLS, -1 - не найден) */
int find_comp(char *name, char *names[])
{
    int i;
    for (i = 0; i < COMP; i++) {
        if (strcmp(name, names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

/* Разбор строки формата компонент;время;значение */
int parse_line(const char *line, char *names[], Series *s)
{
    char buf[LINE_SIZE];
    char *tok_name, *tok_time, *tok_val;
    char ch;
    int c, t;
    double val;

    strncpy(buf, line, LINE_SIZE - 1);
    buf[LINE_SIZE - 1] = '\0';

    tok_name = strtok(buf, ";\r\n");
    while (tok_name != NULL) {
        tok_time = strtok(NULL, ";\r\n");
        tok_val = strtok(NULL, ";\r\n");
        if (tok_time == NULL || tok_val == NULL) {
            return ERR_FORMAT;
        }

        if (sscanf(tok_time, "%d %c", &t, &ch) != 1) {
            return ERR_FORMAT;
        }
        if (sscanf(tok_val, "%lf %c", &val, &ch) != 1) {
            return ERR_FORMAT;
        }

        c = find_comp(tok_name, names);
        if (c < 0) {
            return ERR_NAME;
        }
        if (t < 1 || t > MAX_T) {
            return ERR_TIME;
        }
        if (val <= 0) {
            return ERR_VALUE;
        }
        if (s->has[c][t] == 1) {
            return ERR_DOUBLE;
        }

        s->x[c][t] = val;
        s->has[c][t] = 1;
        s->count++;
        if (t > s->n) {
            s->n = t;
        }

        tok_name = strtok(NULL, ";\r\n");
    }
    return OK;
}

/* Чтение телеметрии из файла до конца */
int read_file(char *filename, char *names[], Series *s)
{
    FILE *f;
    char buf[LINE_SIZE];
    int code;

    f = fopen(filename, "r");
    if (f == NULL) {
        return ERR_OPEN;
    }

    while (fgets(buf, LINE_SIZE, f) != NULL) {
        code = parse_line(buf, names, s);
        if (code != OK) {
            fclose(f);
            return code;
        }
    }

    fclose(f);
    if (s->count == 0) {
        return ERR_EMPTY;
    }
    return OK;
}

/* Вывод сообщения об ошибке */
void print_error(int code)
{
    switch (code) {
    case ERR_OPEN:
        printf("Ошибка: не удалось открыть файл.\n");
        break;
    case ERR_EMPTY:
        printf("Ошибка: файл пустой или не содержит данных.\n");
        break;
    case ERR_FORMAT:
        printf("Ошибка: неверный формат записи (нужно компонент;время;значение).\n");
        break;
    case ERR_NAME:
        printf("Ошибка: неизвестный код компонента.\n");
        break;
    case ERR_TIME:
        printf("Ошибка: номер отсчёта вне диапазона 1..%d.\n", MAX_T);
        break;
    case ERR_VALUE:
        printf("Ошибка: значение должно быть больше нуля.\n");
        break;
    case ERR_DOUBLE:
        printf("Ошибка: повторное измерение на одном отсчёте.\n");
        break;
    default:
        break;
    }
}

/* Показатель Q[i] = ln(X[i]) - ln(X[i-k]) */
double calc_q(double x_cur, double x_prev)
{
    return log(x_cur) - log(x_prev);
}

/* Прирост N[i] = (X[i] - X[i-k]) / D */
double calc_norm(double x_cur, double x_prev)
{
    return (x_cur - x_prev) / D_NORM;
}

/* 1 - если Q[i] больше предыдущего и следующего */
int check_state(double q[], int ok[], int i, int n)
{
    if (i < 2 || i > n - 1) {
        return 0;
    }
    if (!ok[i - 1] || !ok[i] || !ok[i + 1]) {
        return 0;
    }
    if (q[i] > q[i - 1] && q[i] > q[i + 1]) {
        return 1;
    }
    return 0;
}

/* Проверка инцидента: хотя бы один компонент в аномалии */
Incident check_incident(int time, int state[])
{
    Incident inc;
    int c;

    inc.time = time;
    inc.count = 0;
    for (c = 0; c < COMP; c++) {
        if (state[c] == 1) {
            inc.count++;
        }
    }
    inc.type = (inc.count > 0) ? 1 : 0;
    return inc;
}

/* Вычисление показателей, состояний, инцидентов и пиков */
void analyze(Series *s, int k, Results *r)
{
    int c, i;
    int state[COMP];

    for (c = 0; c < COMP; c++) {
        for (i = k + 1; i <= s->n; i++) {
            if (s->has[c][i] && s->has[c][i - k]
                && s->x[c][i] > 0 && s->x[c][i - k] > 0) {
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

/* Тренд по первому и последнему измерению */
int calc_trend(double x[], int has[], int n)
{
    double a[SIZE];
    int count = collect(x, has, 1, n, a);

    if (count < 2) {
        return TREND_NONE;
    }
    if (a[count - 1] > a[0]) {
        return TREND_UP;
    }
    if (a[count - 1] < a[0]) {
        return TREND_DOWN;
    }
    return TREND_FLAT;
}

/* Поиск самого длинного периода роста (sign = 1) или снижения (sign = -1) */
Period find_longest_period(double x[], int has[], int n, int sign)
{
    Period best = { 0, 0 };
    int start = 0;
    int i, ok;

    for (i = 2; i <= n; i++) {
        ok = 0;
        if (has[i - 1] && has[i]) {
            if (sign == 1 && x[i] > x[i - 1]) {
                ok = 1;
            }
            if (sign == -1 && x[i] < x[i - 1]) {
                ok = 1;
            }
        }

        if (ok) {
            if (start == 0) {
                start = i - 1;
            }
            if (best.start == 0 || (i - start) > (best.end - best.start)) {
                best.start = start;
                best.end = i;
            }
        } else {
            start = 0;
        }
    }
    return best;
}

/* Локальные пики ряда X */
int find_peaks(double x[], int has[], int n, int peaks[])
{
    int i, count = 0;

    for (i = 2; i < n; i++) {
        if (has[i - 1] && has[i] && has[i + 1]) {
            if (x[i] > x[i - 1] && x[i] > x[i + 1]) {
                peaks[count] = i;
                count++;
            }
        }
    }
    return count;
}

/* Сбор существующих значений в массив */
int collect(double v[], int has[], int from, int to, double out[])
{
    int i, count = 0;

    for (i = from; i <= to; i++) {
        if (has[i]) {
            out[count] = v[i];
            count++;
        }
    }
    return count;
}

double calc_mean(double a[], int n)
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

double calc_min(double a[], int n)
{
    int i;
    double m;

    if (n <= 0) {
        return 0;
    }
    m = a[0];
    for (i = 1; i < n; i++) {
        if (a[i] < m) {
            m = a[i];
        }
    }
    return m;
}

double calc_max(double a[], int n)
{
    int i;
    double m;

    if (n <= 0) {
        return 0;
    }
    m = a[0];
    for (i = 1; i < n; i++) {
        if (a[i] > m) {
            m = a[i];
        }
    }
    return m;
}

double calc_range(double a[], int n)
{
    return calc_max(a, n) - calc_min(a, n);
}

/* Коэффициент вариации в % (0 - вычислить нельзя) */
int calc_coefficient_of_variation(double a[], int n, double *cv)
{
    int i;
    double mean, sum = 0;

    if (n < 2) {
        return 0;
    }
    mean = calc_mean(a, n);
    if (fabs(mean) < 1e-9) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        sum += (a[i] - mean) * (a[i] - mean);
    }
    *cv = sqrt(sum / n) / fabs(mean) * 100.0;
    return 1;
}

/* Средние первой и второй половины интервала */
int compare_interval_parts(double v[], int has[], int n,
                           double *first, double *second)
{
    double a[SIZE], b[SIZE];
    int na = collect(v, has, 1, n / 2, a);
    int nb = collect(v, has, n / 2 + 1, n, b);

    if (na == 0 || nb == 0) {
        return 0;
    }
    *first = calc_mean(a, na);
    *second = calc_mean(b, nb);
    return 1;
}

/* Поиск компонента с наибольшим коэффициентом вариации X */
int compare_components(Series *s)
{
    double a[SIZE];
    double cv, best_cv = 0;
    int c, count, best = -1;

    for (c = 0; c < COMP; c++) {
        count = collect(s->x[c], s->has[c], 1, s->n, a);
        if (calc_coefficient_of_variation(a, count, &cv)) {
            if (best == -1 || cv > best_cv) {
                best = c;
                best_cv = cv;
            }
        }
    }
    return best;
}

void print_indicators(Series *s, Results *r, char *names[])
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
                printf("%s, t=%d: |N| превышает L (%.1f)\n", names[c], i, L_LIMIT);
            }
        }
    }
}

void print_incidents(Series *s, Results *r, char *names[])
{
    int c, i;
    int total = 0, joint = 0;

    printf("\nСостояния компонентов и инциденты\n");
    for (i = 1; i <= s->n; i++) {
        printf("t=%d:", i);
        for (c = 0; c < COMP; c++) {
            printf(" %s=%s", names[c], r->state[c][i] ? "АНОМАЛИЯ" : "НОРМА");
        }
        printf(" | Incident{time=%d, type=%d, count=%d}\n",
               r->incidents[i].time,
               r->incidents[i].type,
               r->incidents[i].count);

        if (r->incidents[i].type == 1) {
            total++;
        }
        if (r->incidents[i].count >= 2) {
            joint++;
        }
    }
    printf("Всего инцидентов: %d, совместных событий: %d\n", total, joint);
}

void print_dynamics(Series *s, Results *r, char *names[])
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

        if (up.start > 0) {
            printf("  самый длинный рост: t=%d..%d\n", up.start, up.end);
        } else {
            printf("  периодов роста нет\n");
        }

        if (down.start > 0) {
            printf("  самое длинное снижение: t=%d..%d\n", down.start, down.end);
        } else {
            printf("  периодов снижения нет\n");
        }

        printf("  пики X:");
        if (r->peak_count[c] == 0) {
            printf(" нет\n");
        } else {
            for (i = 0; i < r->peak_count[c]; i++) {
                printf(" t=%d", r->peaks[c][i]);
            }
            printf("\n");
        }

        found = 0;
        printf("  пики Q (аномалии):");
        for (i = 1; i <= s->n; i++) {
            if (r->state[c][i] == 1) {
                printf(" t=%d", i);
                found++;
            }
        }
        if (found == 0) {
            printf(" нет");
        }
        printf("\n");
    }
}

void print_stats_row(const char *title, double v[], int has[], int n)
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

void print_statistics(Series *s, Results *r, char *names[])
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

/* Запись инцидентов в файл */
int save_journal(const char *filename, Results *r, int n)
{
    FILE *f = fopen(filename, "w");
    int i;

    if (f == NULL) {
        return 0;
    }
    for (i = 1; i <= n; i++) {
        if (r->incidents[i].type == 1) {
            fprintf(f, "time=%d type=%d count=%d\n",
                    r->incidents[i].time,
                    r->incidents[i].type,
                    r->incidents[i].count);
        }
    }
    fclose(f);
    return 1;
}

void run_analysis(Series *s, int k, char *names[])
{
    Results r = { 0 };

    printf("\nЗаписей: %d, отсчётов: %d, k = %d\n", s->count, s->n, k);
    if (s->n <= k) {
        printf("Для k = %d недостаточно отсчётов, Q не вычисляется.\n", k);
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
