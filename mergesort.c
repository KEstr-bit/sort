#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#include "mergesort.h"

/* Объявление функции слияния */
static void merge(int *a, int *tmp, int left, int mid, int right, int offset);

/* Итеративная сортировка слиянием. */
void mergesort(int *a, int l, int r) {
    int n;      /* Размер массива*/ 
    int step, start, mid, end;
    int *tmp;   /* Временный буфер для результатов слияния*/

    /* Если диапазон содержит менее двух элементов или массив пуст */
    if (a == NULL || l >= r) return;

    n = r - l + 1;
    tmp = malloc(n * sizeof(int));
    if (tmp == NULL) return;

    /* Внешний цикл перебирает размер сливаемых подмассивов. */
    for (step = 1; step < n; step *= 2) {

        /* Внутренний цикл перебирает стартовые позиции пар блоков. */
        for (start = l; start <= r - step; start += 2 * step) {
            mid = start + step - 1;
            end = start + 2 * step - 1;
            if (end > r) {
                end = r;
            }
            merge(a, tmp, start, mid, end, l);
        }
    }

    free(tmp);
}

/* Объявление внутренней рекурсивной функции сортировки*/
static void internal_recsort(int *a, int *tmp, int l, int r, int threads, int offset);

/* Многопоточная сортировка слиянием */
void mergesortMT(int *a, int l, int r, int threads) {
    int n;
    int *tmp;

    if (a == NULL || l >= r) return;

    n = r - l + 1;
    tmp = malloc(n * sizeof(int));
    if (tmp == NULL) return;

    internal_recsort(a, tmp, l, r, threads, l);

    free(tmp);
}

/*
 * Вспомогательная процедура слияния двух отсортированных подмассивов:
 * a[left...mid] и a[mid+1...right].
 *
 * Параметры:
 *   a      - исходный массив;
 *   tmp    - временный буфер для записи результата слияния;
 *   left   - индекс начала левой части;
 *   mid    - индекс конца левой части;
 *   right  - индекс конца правой части;
 *   offset - смещение индексов в буфере tmp относительно массива a.
 */
static void merge(int *a, int *tmp, int left, int mid, int right, int offset) {
    int i = left;
    int j = mid + 1;
    int k = left;

    /* Сравниваем элементы двух частей и записываем меньший во временный буфер */
    while (i <= mid && j <= right) {
        if (a[i] <= a[j]) {
            tmp[k - offset] = a[i++];
        } else {
            tmp[k - offset] = a[j++];
        }
        k++;
    }

    /* Дописываем оставшиеся элементы из левой части */
    while (i <= mid) {
        tmp[k++ - offset] = a[i++];
    }

    /* Дописываем оставшиеся элементы из правой части */
    while (j <= right) {
        tmp[k++ - offset] = a[j++];
    }

    /* Копируем отсортированный участок из временного буфера обратно в массив a */
    for (i = left; i <= right; i++) {
        a[i] = tmp[i - offset];
    }
}


/* Аргументы для многопоточной сортировки */
typedef struct {
    int *a;
    int *tmp;
    int l;
    int r;
    int threads;
    int offset;
} MTArgs;

static void* mt_worker(void *arg);

/* Внутренняя рекурсивная функция */
static void internal_recsort(int *a, int *tmp, int l, int r, int threads, int offset) {
    int mid, left_threads, right_threads;
    pthread_t thread;
    MTArgs left_arg;

    if (l >= r) return;

    /* 
     * Если остался 1 поток или подмассив мал, выполняем 
     * сортировку обычной сортировкой слиянием.
     */
    if (threads <= 1 || (r - l) < 2048) {
        mergesort(a, l, r);
        return;
    }

    mid = l + (r - l) / 2;
    left_threads = threads / 2;
    right_threads = threads - left_threads;

    left_arg.a = a;
    left_arg.tmp = tmp;
    left_arg.l = l;
    left_arg.r = mid;
    left_arg.threads = left_threads;
    left_arg.offset = offset;

    /* Запуск левой половины в параллельном потоке */
    pthread_create(&thread, NULL, mt_worker, &left_arg);

    /* Сортировка правой половины в текущем потоке */
    internal_recsort(a, tmp, mid + 1, r, right_threads, offset);

    /* Ожидание завершения левого потока */
    pthread_join(thread, NULL);

    /* Последовательное слияние двух отсортированных половин */
    merge(a, tmp, l, mid, r, offset);
}

static void* mt_worker(void *arg) {
    MTArgs *args = (MTArgs*)arg;
    internal_recsort(args->a, args->tmp, args->l, args->r, args->threads, args->offset);
    return NULL;
}


