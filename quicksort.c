#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <limits.h>

#include "quicksort.h"

/* Классическая быстрая сортировка */
void quicksort(int *a, int l, int r) {
    int pivot, i, j, tmp;

    /* В диапазоне меньше двух элементов - сортировать нечего. */
    if (l < r) {
        /* В качестве опорного элемента выбираем элемент из середины диапазона. */
        pivot = a[l + (r - l) / 2];
        i = l;
        j = r;
        /* 
         * Двигаем указатели навстречу друг другу и меняем местами
         * элементы, оказавшиеся не на своей стороне относительно опорного.
         */
        while (i <= j) {
            /* Ищем слева первый элемент, не меньший опорного. */
            while (a[i] < pivot) i++;
            /* Ищем справа первый элемент, не больший опорного. */
            while (a[j] > pivot) j--;
            /* Если указатели ещё не пересеклись - меняем пару местами
               и сдвигаем оба указателя. */
            if (i <= j) {
                tmp = a[i];
                a[i] = a[j];
                a[j] = tmp;
                i++;
                j--;
            }
        }

        /* Рекурсивные вызовы для левой и правой части. */
        quicksort(a, l, j);
        quicksort(a, i, r);
    }
}

/* Аргументы для потока этапа 1 */
typedef struct {
    int id;          /* номер потока (0...p-1) */
    int p;           /* общее число потоков */
    int n;           /* размер массива */
    int *array;      /* исходный массив */
    int *samples;    /* общий буфер семплов */
} Phase1Args;

/* Аргументы для потока этапа 3 */
typedef struct {
    int id;             /* номер потока */
    int p;              /* общее число потоков */
    int n;              /* размер массива */
    int *array;         /* локальный участок отсортированный на этапе 1 */
    int *pivots;        /* глобальные разделители (p-1 штук) */
    int **parts_start;  /* [поток][группа] - стартовый индекс группы */
    int **parts_size;   /* [поток][группа] - длина группы */
} Phase3Args;

/* Аргументы для потока этапа 4 */
typedef struct {
    int id;            /* номер потока */
    int p;             /* общее число потоков */
    int *array;        /* исходный массив */
    int *final_array;  /* итоговый массив */
    int *offsets;      /* смещения для записи каждой группы */
    int **parts_start; /* [поток][группа] - стартовый индекс группы */
    int **parts_size;  /* [поток][группа] - длина группы */
} Phase4Args;

/* Предварительные объявления функций потоков */
void* phase1(void *arg);
void* phase3(void *arg);
void* phase4(void *arg);

/*
 *  Параллельная сортировка методом регулярной выборки.
 *
 *  Общая схема алгоритма:
 *    Этап 1: каждый поток сортирует свой участок и выбирает p семплов.
 *    Этап 2: ведущий поток сортирует все семплы и выбирает p-1 разделителей.
 *    Этап 3: каждый поток делит свой участок на p групп по разделителям.
 *    Этап 4: потоки параллельно сливают cвои группы от всех потоков.
 *    Этап 5: результат копируется обратно в исходный массив.
 */
void psrs_sort(int *array, int n, int p) {
    int i, j, prev_part_size;
    int *samples;               /* все семплы со всех потоков (p*p штук). */
    int *pivots;                /* глобальные разделители (p-1 штук). */
    int **parts_start;          /* [поток][группа] - стартовый индекс группы */
    int **parts_size;           /* [поток][группа] - длина группы */
    int *offsets;               /* позиция в итоговом массиве, куда j должен писать. */
    int *final_array;           /* собранный результат до копирования обратно в array. */
    pthread_t *threads;         /* идентификаторы потоков. */
    Phase1Args *args1;
    Phase3Args *args3;
    Phase4Args *args4;

    /* Если в массиве меньше двух элементов - ничего не делаем */
    if (n <= 1) return;
    /* Потоков не может быть больше, чем элементов. */
    if (p > n) p = n;

    /* Выделение вспомогательных буферов. */
    samples = malloc(p * p * sizeof(int));
    pivots = malloc((p - 1) * sizeof(int));

    parts_start = malloc(p * sizeof(int*));
    parts_size = malloc(p * sizeof(int*));
    for (i = 0; i < p; i++) {
        parts_start[i] = malloc(p * sizeof(int));
        parts_size[i] = malloc(p * sizeof(int));
    }
    
    offsets = malloc(p * sizeof(int));
    final_array = malloc(n * sizeof(int));

    threads = malloc(p * sizeof(pthread_t));

    /*
     * Этап 1: Разделение, локальная сортировка (quicksort) и семплинг
     * Запускаем p потоков, каждый выполняет phase1 для своего диапазона индексов.
     */
    args1 = malloc(p * sizeof(Phase1Args));
    for (i = 0; i < p; i++) {
        args1[i].id = i;
        args1[i].p = p;
        args1[i].n = n;
        args1[i].array = array;
        args1[i].samples = samples;
        pthread_create(&threads[i], NULL, phase1, &args1[i]);
    }
    /* Дожидаемся завершения всех потоков, прежде чем использовать семплы. */
    for (i = 0; i < p; i++) pthread_join(threads[i], NULL);
    free(args1);

    /* Этап 2: Cортируем весь массив семплов (размер p*p). */
    quicksort(samples, 0, p * p - 1);

    /* Выбираем p-1 разделителей из отсортированных семплов. */
    for (j = 0; j < p - 1; j++) {
        pivots[j] = samples[(j + 1) * p + p / 2 - 1];
    }

    /*
     * Этап 3: разбиение локальных данных
     * Каждый поток делит свой отсортированный участок на p групп
     * по выбранным разделителям, используя бинарный поиск.
     */
    args3 = malloc(p * sizeof(Phase3Args));
    for (i = 0; i < p; i++) {
        args3[i].id = i;
        args3[i].p = p;
        args3[i].n = n;
        args3[i].array = array;
        args3[i].pivots = pivots;
        args3[i].parts_start = parts_start;
        args3[i].parts_size = parts_size;
        pthread_create(&threads[i], NULL, phase3, &args3[i]);
    }
    for (i = 0; i < p; i++) pthread_join(threads[i], NULL);
    free(args3);

    /* Вычисляем смещения (offsets) для итогового массива, чтобы потоки не пересекались. */
    offsets[0] = 0;
    for (j = 1; j < p; j++) {
        prev_part_size = 0;
        /* Суммируем размеры (j-1)-й группы от каждого потока. */
        for (i = 0; i < p; i++) {
            prev_part_size += parts_size[i][j - 1];
        }
        offsets[j] = offsets[j - 1] + prev_part_size;
    }

    /*
     * Этап 4: слияние групп
     * Поток j собирает j-е группы элементов со всех потоков и сливает их
     * в свой участок выходного массива.
     */
    args4 = malloc(p * sizeof(Phase4Args));
    for (j = 0; j < p; j++) {
        args4[j].id = j;
        args4[j].p = p;
        args4[j].array = array;
        args4[j].final_array = final_array;
        args4[j].offsets = offsets;
        args4[j].parts_start = parts_start;
        args4[j].parts_size = parts_size;
        pthread_create(&threads[j], NULL, phase4, &args4[j]);
    }
    for (j = 0; j < p; j++) pthread_join(threads[j], NULL);
    free(args4);

    /* Этап 5: Запись результатов в исходный массив. */
    for (i = 0; i < n; i++) {
        array[i] = final_array[i];
    }

    /* Очистка памяти */
    free(samples);
    free(pivots);
    for (i = 0; i < p; i++) {
        free(parts_start[i]);
        free(parts_size[i]);
    }
    free(parts_start);
    free(parts_size);
    free(offsets);
    free(final_array);
    free(threads);
}

/*
 * Фаза 1: локальная сортировка и регулярная выборка.
 *
 * Каждый поток:
 *   1) определяет свой непересекающийся диапазон [start; end) в массиве
 *   2) сортирует его быстрой сортировкой
 *   3) выбирает p семплов с равномерным шагом и кладёт их в общий буфер.
 */
void* phase1(void *arg) {
    Phase1Args *a = (Phase1Args*)arg;
    int start, end, n_local, j;

    /* Начало диапазона: поток id отвечает за участок [start; end). */
    start = a->id * (a->n / a->p);
    /* Последний поток берёт на себя остаток, чтобы захватить все элементы. */
    end = (a->id == a->p - 1) ? a->n : (a->id + 1) * (a->n / a->p);
    n_local = end - start;

    /* Сортировка локального куска массива. */
    quicksort(a->array, start, end - 1);

    /* Формирование вспомогательного массива семплов. */
    for (j = 0; j < a->p; j++) {
        a->samples[a->id * a->p + j] = a->array[start + (j * n_local) / a->p];
    }
    return NULL;
}


/*
 * Фаза 3: разбиение локальных данных на основе опорных элементов.
 *
 * Поток делит свой отсортированный участок на p групп:
 *   группа 0: элементы <= pivots[0]
 *   группа 1: pivots[0] < элементы <= pivots[1]
 *   ...
 *   группа p-1: элементы > pivots[p-2]
 * Поскольку участок уже отсортирован, границы находятся бинарным поиском.
 */
void* phase3(void *arg) {
    Phase3Args *a = (Phase3Args*)arg;
    int start, end, curr_idx, j, piv;
    int left, right, mid, pos;

    /* Тот же расчёт диапазона, что и в первой фазе */
    start = a->id * (a->n / a->p);
    end = (a->id == a->p - 1) ? a->n : (a->id + 1) * (a->n / a->p);

    curr_idx = start;
    /* Обрабатываем первые p-1 групп. */
    for (j = 0; j < a->p - 1; j++) {
        piv = a->pivots[j];

        /* Бинарный поиск границы. */
        left = curr_idx;
        right = end - 1;
        pos = end;
        while (left <= right) {
            mid = left + (right - left) / 2;
            if (a->array[mid] > piv) {
                /* mid - кандидат на границу; ищем, нет ли границы левее. */
                pos = mid;
                right = mid - 1;
            } else {
                /* array[mid] <= piv - граница точно правее mid. */
                left = mid + 1;
            }
        }
        /* Запоминаем группу j: где начинается и сколько элементов содержит. */
        a->parts_start[a->id][j] = curr_idx;
        a->parts_size[a->id][j] = pos - curr_idx;
        /* Сдвигаем границу к началу следующей группы. */
        curr_idx = pos;
    }
    /* Запись последней группы. */
    a->parts_start[a->id][a->p - 1] = curr_idx;
    a->parts_size[a->id][a->p - 1] = end - curr_idx;

    return NULL;
}

/*
 * Фаза 4: слияние частей из каждого потока.
 *
 * Поток id собирает свою группу от всех потоков: это p отсортированных
 * кусков, которые нужно слить в один отсортированный блок.
 */
void* phase4(void *arg) {
    Phase4Args *a = (Phase4Args*)arg;
    int total_size, written, i, min_val, min_idx, val;
    int *out;            /* указатель на начало записи в выходном массиве. */
    int *heads_idx;      /* сколько элементов из i-го потока уже записано в результат. */

    total_size = 0;

    /* Считаем размер сливаемых данных, чтобы не выйти за границы. */
    for (i = 0; i < a->p; i++) {
        total_size += a->parts_size[i][a->id];
    }

    out = a->final_array + a->offsets[a->id];
    heads_idx = calloc(a->p, sizeof(int));
    written = 0;

    /* На каждой итерации выбираем минимальный текущий элемент
       среди всех p потоков и записываем его в выходной массив. */
    while (written < total_size) {
        min_val = INT_MAX;
        min_idx = -1;
        /* Линейный поиск минимума среди непустых входных потоков. */
        for (i = 0; i < a->p; i++) {
            if (heads_idx[i] < a->parts_size[i][a->id]) {
                val = a->array[a->parts_start[i][a->id] + heads_idx[i]];
                if (min_idx == -1 || val < min_val) {
                    min_val = val;
                    min_idx = i;
                }
            }
        }
        /* Записываем найденный минимум и продвигаем голову соответствующего потока. */
        out[written] = min_val;
        written++;
        heads_idx[min_idx]++;
    }
    free(heads_idx);
    return NULL;
}
