#include <stdio.h>
#include <string.h>
#include <math.h>

#define COMP 3
#define N 5
#define K 3

typedef struct { int time; int type; int count; } Incident;

int find_comp(const char *name, const char *names[]);
int read_data(const char *line, const char *names[], double x[][N + 1]);
int read_data_file(const char *filename, const char *names[], double x[][N + 1]);
double calc_q(double x_cur, double x_prev);
int check_state(const double q[], const int ok[], int i);
Incident check_incident(int time, const int state[]);

int main(int argc, char *argv[])
{
    const char *names[COMP] = { "LOG", "QUE", "TLS" };
    const char *line =
        "LOG;1;45.5;LOG;3;46.5;QUE;5;53.0;QUE;1;55.6;TLS;5;30.9;LOG;5;52.9;"
        "QUE;3;57.0;QUE;2;53.6;TLS;3;32.4;TLS;1;33.9;LOG;4;47.0;TLS;4;31.6;"
        "LOG;2;46.0";
    double x[COMP][N + 1] = { { 0 } }; 
    double q[COMP][N + 1] = { { 0 } };  
    int q_ok[COMP][N + 1] = { { 0 } };  
    int state[COMP];                    
    int c, i, count;
    Incident inc;

    printf("Программа анализа телеметрии облачной инфраструктуры \n");
    printf("Показатель Q[i] = ln X[i] - ln X[i-k], k = %d\n\n", K);

    if (argc > 1) {
        count = read_data_file(argv[1], names, x);
    } else {
        count = read_data(line, names, x);          
    }
    if (count < 0) {
        printf("Ошибка в исходных данных\n");
        return 1;
    }
    for (c = 0; c < COMP; c++) {
        for (i = K + 1; i <= N; i++) {
            if (x[c][i] > 0 && x[c][i - K] > 0) {
                q[c][i] = calc_q(x[c][i], x[c][i - K]);
                q_ok[c][i] = 1;
            }
        }
    }

    printf("Показатель Q (n/a - вычислить нельзя):\n");
    printf("Комп.     t=1      t=2      t=3      t=4      t=5\n");
    for (c = 0; c < COMP; c++) {
        printf("%s ", names[c]);
        for (i = 1; i <= N; i++) {
            if (q_ok[c][i]) {
                printf("%9.5f", q[c][i]);
            } else {
                printf("%9s", "n/a");
            }
        }
        printf("\n");
    }

    printf("\nСостояния компонентов и инциденты:\n");
    for (i = 1; i <= N; i++) {
        for (c = 0; c < COMP; c++) {
            state[c] = check_state(q[c], q_ok[c], i);
        }
        inc = check_incident(i, state);
        printf("t=%d:", i);
        for (c = 0; c < COMP; c++) {
            printf(" %s=%s", names[c], state[c] ? "АНОМАЛИЯ" : "НОРМА");
        }
        printf(" | Incident{time=%d, type=%d, count=%d} -> %s\n",
               inc.time, inc.type, inc.count,
               inc.type ? "ИНЦИДЕНТ" : "инцидента нет");
    }
    return 0;
}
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
int read_data(const char *line, const char *names[], double x[][N + 1])
{
    char name[10];
    int t, c, used;
    int count = 0;
    double value;

    while (sscanf(line, "%9[^;];%d;%lf%n", name, &t, &value, &used) == 3) {
        c = find_comp(name, names);
        if (c < 0 || t < 1 || t > N || value <= 0) {
            return -1;
        }
        x[c][t] = value;
        count++;
        line += used;
        if (*line == ';') {
            line++;
        }
    }
    if (*line != '\0' && *line != '\n' && *line != '\r') {
        return -1;
    }
    return count;
}
int read_data_file(const char *filename, const char *names[], double x[][N + 1])
{
    char buf[512];
    FILE *f;
    int too_long;

    f = fopen(filename, "r");
    if (f == NULL) {
        return -1;
    }
    if (fgets(buf, sizeof(buf), f) == NULL) {
        fclose(f);
        return -1;
    }
    too_long = (strchr(buf, '\n') == NULL && !feof(f));
    fclose(f);
    if (too_long) {
        return -1;
    }
    return read_data(buf, names, x);
}
double calc_q(double x_cur, double x_prev)
{
    return log(x_cur) - log(x_prev);
}
int check_state(const double q[], const int ok[], int i)
{
    if (i < 2 || i > N - 1) {
        return 0;
    }
    if (!ok[i - 1] || !ok[i] || !ok[i + 1]) {
        return 0;
    }
    return q[i] > q[i - 1] && q[i] > q[i + 1];
}
Incident check_incident(int time, const int state[])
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
    inc.type = (inc.count > 0);
    return inc;
}
