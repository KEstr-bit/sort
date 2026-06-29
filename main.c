#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "quicksort.h"
#include "mergesort.h"
#include "external_sort.h"

#define NUM_THREADS 4

/* Функция для получения точного времени в секундах */
double get_time_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* Проверка, отсортирован ли массив по возрастанию */
int is_sorted(const int *a, int n) {
    for (int i = 0; i < n - 1; i++) {
        if (a[i] > a[i + 1]) {
            return 0;
        }
    }
    return 1;
}

/* Красивый вывод массива: целиком (если маленький) или частично (если большой) */
void print_array_sample(const int *a, int n) {
    printf("[");
    if (n <= 20) {
        for (int i = 0; i < n; i++) {
            printf("%d", a[i]);
            if (i < n - 1) {
                printf(", ");
            }
        }
    } else {
        /* Первые 10 элементов */
        for (int i = 0; i < 10; i++) {
            printf("%d, ", a[i]);
        }
        printf("... (пропущено %d элементов) ... ", n - 20);
        /* Последние 10 элементов */
        for (int i = n - 10; i < n; i++) {
            printf("%d", a[i]);
            if (i < n - 1) {
                printf(", ");
            }
        }
    }
    printf("] (размер: %d)\n", n);
}

/* Копирование массива */
int* copy_array(const int *src, int n) {
    int *dst = (int *)malloc(n * sizeof(int));
    if (dst == NULL) {
        fprintf(stderr, "Ошибка выделения памяти для копирования массива!\n");
        exit(EXIT_FAILURE);
    }
    memcpy(dst, src, n * sizeof(int));
    return dst;
}

/* Запуск тестов набора алгоритмов на одном массиве */
void test_all_algorithms(const char *test_case_name, const int *original, int n) {
    printf("\n======================================================================\n");
    printf(" ТЕСТОВЫЙ НАБОР: %s (размер: %d)\n", test_case_name, n);
    printf("======================================================================\n");
    
    printf("Исходный массив:\n");
    print_array_sample(original, n);
    printf("\n");

    int *arr_copy;
    double start_time, end_time, elapsed;
    int sorted_ok;

    /* ------------------------------------
     * 1. QuickSort
     * ------------------------------------ */
    arr_copy = copy_array(original, n);
    printf("--> Запуск QuickSort...\n");
    start_time = get_time_sec();
    quicksort(arr_copy, 0, n - 1);
    end_time = get_time_sec();
    elapsed = end_time - start_time;
    sorted_ok = is_sorted(arr_copy, n);
    
    printf("    Отсортированный массив:\n    ");
    print_array_sample(arr_copy, n);
    printf("    Время выполнения: %.6f сек\n", elapsed);
    printf("    Проверка корректности: %s\n\n", sorted_ok ? "УСПЕШНО" : "ОШИБКА!");
    free(arr_copy);

    /* ------------------------------------
     * 2. PSRS Sort
     * ------------------------------------ */
    arr_copy = copy_array(original, n);
    printf("--> Запуск PSRS Sort (потоков: %d)...\n", NUM_THREADS);
    start_time = get_time_sec();
    psrs_sort(arr_copy, n, NUM_THREADS);
    end_time = get_time_sec();
    elapsed = end_time - start_time;
    sorted_ok = is_sorted(arr_copy, n);

    printf("    Отсортированный массив:\n    ");
    print_array_sample(arr_copy, n);
    printf("    Время выполнения: %.6f сек\n", elapsed);
    printf("    Проверка корректности: %s\n\n", sorted_ok ? "УСПЕШНО" : "ОШИБКА!");
    free(arr_copy);

    /* ------------------------------------
     * 3. MergeSort
     * ------------------------------------ */
    arr_copy = copy_array(original, n);
    printf("--> Запуск MergeSort (итеративный)...\n");
    start_time = get_time_sec();
    mergesort(arr_copy, 0, n - 1);
    end_time = get_time_sec();
    elapsed = end_time - start_time;
    sorted_ok = is_sorted(arr_copy, n);

    printf("    Отсортированный массив:\n    ");
    print_array_sample(arr_copy, n);
    printf("    Время выполнения: %.6f сек\n", elapsed);
    printf("    Проверка корректности: %s\n\n", sorted_ok ? "УСПЕШНО" : "ОШИБКА!");
    free(arr_copy);

    /* ------------------------------------
     * 4. MergeSort MT (Multi-Threaded)
     * ------------------------------------ */
    arr_copy = copy_array(original, n);
    printf("--> Запуск MergeSort MT (потоков: %d)...\n", NUM_THREADS);
    start_time = get_time_sec();
    mergesortMT(arr_copy, 0, n - 1, NUM_THREADS);
    end_time = get_time_sec();
    elapsed = end_time - start_time;
    sorted_ok = is_sorted(arr_copy, n);

    printf("    Отсортированный массив:\n    ");
    print_array_sample(arr_copy, n);
    printf("    Время выполнения: %.6f сек\n", elapsed);
    printf("    Проверка корректности: %s\n\n", sorted_ok ? "УСПЕШНО" : "ОШИБКА!");
    free(arr_copy);
}

/* Тестирование внешней k-путевой сортировки слиянием */
void test_external_sort(void) {
    const char *in_filename = "external_input.bin";
    const char *out_filename = "external_output.bin";
    const int num_elements = 100000;  /* 100 тысяч чисел */
    const size_t run_size = 10;        /* Размер серии в ОЗУ */
    const int k = 4;                  /* 4-путевое слияние */

    printf("\n======================================================================\n");
    printf("                 ТЕСТИРОВАНИЕ ВНЕШНЕЙ СОРТИРОВКИ \n");
    printf("======================================================================\n");
    printf("Параметры:\n");
    printf("  Количество элементов: %d\n", num_elements);
    printf("  Размер серии (run_size): %zu элементов\n", run_size);
    printf("  Количество путей слияния (k): %d\n", k);

    /* Генерируем массив случайных чисел для записи в файл */
    int *orig_data = (int *)malloc(num_elements * sizeof(int));
    if (orig_data == NULL) {
        fprintf(stderr, "Ошибка выделения памяти для теста внешней сортировки!\n");
        return;
    }
    for (int i = 0; i < num_elements; i++) {
        orig_data[i] = rand() % 1000000;
    }

    /* Записываем данные в бинарный файл */
    FILE *fin = fopen(in_filename, "wb");
    if (fin == NULL) {
        fprintf(stderr, "Не удалось создать входной файл %s для внешней сортировки!\n", in_filename);
        free(orig_data);
        return;
    }
    size_t written = fwrite(orig_data, sizeof(int), num_elements, fin);
    fclose(fin);

    if (written != (size_t)num_elements) {
        fprintf(stderr, "Ошибка записи во входной файл!\n");
        free(orig_data);
        return;
    }

    printf("\nВходные данные успешно записаны в файл '%s'.\n", in_filename);
    printf("Первые 10 чисел в файле:\n");
    printf("  ");
    for (int i = 0; i < 10; i++) {
        printf("%d ", orig_data[i]);
    }
    printf("...\n");

    /* Запуск внешней сортировки с замером времени */
    printf("\n--> Запуск external_kway_sort...\n");
    double start_time = get_time_sec();
    int res = external_kway_sort(in_filename, out_filename, run_size, k);
    double end_time = get_time_sec();
    double elapsed = end_time - start_time;

    if (res != 0) {
        printf("Ошибка: external_kway_sort завершился с кодом %d!\n", res);
        remove(in_filename);
        free(orig_data);
        return;
    }

    printf("Внешняя сортировка успешно завершена за %.6f сек.\n", elapsed);

    /* Считываем результат из выходного файла для проверки */
    FILE *fout = fopen(out_filename, "rb");
    if (fout == NULL) {
        fprintf(stderr, "Не удалось открыть выходной файл %s!\n", out_filename);
        remove(in_filename);
        free(orig_data);
        return;
    }

    int *sorted_data = (int *)malloc(num_elements * sizeof(int));
    if (sorted_data == NULL) {
        fprintf(stderr, "Ошибка выделения памяти для чтения отсортированных данных!\n");
        fclose(fout);
        remove(in_filename);
        remove(out_filename);
        free(orig_data);
        return;
    }

    size_t read_n = fread(sorted_data, sizeof(int), num_elements, fout);
    fclose(fout);

    if (read_n != (size_t)num_elements) {
        fprintf(stderr, "Ошибка чтения из выходного файла! Прочитано: %zu вместо %d\n", read_n, num_elements);
    } else {
        printf("\nВыходные данные успешно прочитаны из файла '%s'.\n", out_filename);
        printf("Результат внешней сортировки:\n  ");
        print_array_sample(sorted_data, num_elements);
        
        int sorted_ok = is_sorted(sorted_data, num_elements);
        printf("Проверка корректности: %s\n", sorted_ok ? "УСПЕШНО" : "ОШИБКА!");
    }

    /* Очистка */
    free(orig_data);
    free(sorted_data);
    remove(in_filename);
    remove(out_filename);
}

int main(void) {
    /* Настройка генератора случайных чисел */
    srand(42);

    /* 1. Маленький массив */
    {
        int size = 15;
        int *small_arr = (int *)malloc(size * sizeof(int));
        for (int i = 0; i < size; i++) {
            small_arr[i] = (rand() % 201) - 100; /* от -100 до 100 */
        }
        test_all_algorithms("МАЛЕНЬКИЙ СЛУЧАЙНЫЙ МАССИВ", small_arr, size);
        free(small_arr);
    }

    /* 2. Уже отсортированный массив */
    {
        int size = 50000;
        int *sorted_arr = (int *)malloc(size * sizeof(int));
        for (int i = 0; i < size; i++) {
            sorted_arr[i] = i;
        }
        test_all_algorithms("УЖЕ ОТСОРТИРОВАННЫЙ МАССИВ", sorted_arr, size);
        free(sorted_arr);
    }

    /* 3. Отсортированный в обратном порядке массив */
    {
        int size = 50000;
        int *rev_arr = (int *)malloc(size * sizeof(int));
        for (int i = 0; i < size; i++) {
            rev_arr[i] = size - 1 - i;
        }
        test_all_algorithms("ОБРАТНО ОТСОРТИРОВАННЫЙ МАССИВ", rev_arr, size);
        free(rev_arr);
    }

    /* 4. Большой случайный массив */
    {
        int size = 500000;
        int *large_arr = (int *)malloc(size * sizeof(int));
        for (int i = 0; i < size; i++) {
            large_arr[i] = rand() % 1000000;
        }
        test_all_algorithms("БОЛЬШОЙ СЛУЧАЙНЫЙ МАССИВ", large_arr, size);
        free(large_arr);
    }

    /* 5. Тестирование внешней сортировки */
    test_external_sort();

    return 0;
}
