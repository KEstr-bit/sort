#ifndef EXTERNAL_SORT_H
#define EXTERNAL_SORT_H

#include <stddef.h>

/*
 * Внешняя k-путевая сортировка слиянием.
 *
 * Параметры:
 *   input_path  - путь к входному бинарному файлу с элементами int;
 *   output_path - путь к выходному отсортированному файлу;
 *   run_size    - сколько элементов int помещается в оперативную память
 *                 за один проход (размер серии);
 *   k           - количество путей слияния (k >= 2).
 *
 * Возвращает 0 при успехе, -1 при ошибке.
 *
 * Сортирует файл, не помещающийся в ОЗУ, методом внешней
 * k-путевой сортировки слиянием.
 */
int external_kway_sort(const char *input_path, const char *output_path, size_t run_size, int k);

#endif /* EXTERNAL_SORT_H */
