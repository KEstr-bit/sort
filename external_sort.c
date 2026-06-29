#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "external_sort.h"
#include "quicksort.h"

/* Узел min-heap */
typedef struct {
    int value;      /* Текущее значение из файла. */
    int file_idx;   /* Индекс входного run-файла. */
} HeapNode;

/* Просеивает элемент вниз, восстанавливая свойство min-heap. */
static void heap_sift_down(HeapNode *h, int size, int i) {
    while (1) {
        int left = 2 * i + 1;   /* Индекс левого потомка. */
        int right = left + 1;   /* Индекс правого потомка. */
        int smallest = i;       /* Предполагаем, что текущий узел минимальный. */

        /* Если левый потомок меньше текущего минимума, выбираем его. */
        if (left < size && h[left].value < h[smallest].value) {
            smallest = left;
        }
        /* Если правый потомок меньше текущего минимума, выбираем его. */
        if (right < size && h[right].value < h[smallest].value) {
            smallest = right;
        }
        /* Если текущий элемент уже на правильном месте, завершаем просеивание. */
        if (smallest == i) {
            break;
        }
        /* Меняем местами текущий элемент с меньшим потомком. */
        HeapNode tmp = h[i];
        h[i] = h[smallest];
        h[smallest] = tmp;
        i = smallest; /* Продолжаем просеивание с новой позиции. */
    }
}

/* Извлекает минимальный элемент из кучи. */
static HeapNode heap_pop(HeapNode *h, int *size) {
    HeapNode min = h[0];    /* Минимум всегда находится в корне кучи. */
    (*size)--;              /* Уменьшаем логический размер кучи. */

    if (*size > 0) {
        h[0] = h[*size];                /* Переносим последний элемент в корень. */
        heap_sift_down(h, *size, 0);    /* Восстанавливаем порядок в куче. */
    }
    return min;
}

/* Вставляет новый элемент в кучу. */
static void heap_push(HeapNode *h, int *size, HeapNode node) {
    int i = *size;   /* Новая вершина сначала добавляется в конец массива. */
    h[i] = node;
    (*size)++;

    /* Поднимаем элемент вверх, пока он меньше родителя. */
    while (i > 0) {
        int parent = (i - 1) / 2;   /* Индекс родительского узла. */
        if (h[parent].value <= h[i].value) {
            break;
        }

        /* Меняем элемент с родителем, чтобы сохранить свойство min-heap. */
        HeapNode tmp = h[parent];
        h[parent] = h[i];
        h[i] = tmp;
        i = parent;
    }
}

/* 
 * Сливает группу run-файлов в один.
 * run_paths -  содержит пути ко всем текущим run-файлам. 
 * first -      задаёт индекс первого файла в группе.
 * group_k -    задаёт количество файлов в группе и не превышает k. 
 * out_path -   задаёт путь выходного файла. 
 * 
 * Возвращает 0 при успехе и -1 при ошибке. 
 */
static int merge_run_group(char **run_paths, int first, int group_k, const char *out_path) {
    FILE **in;
    FILE *out;
    HeapNode *heap;
    int heap_size;
    int i, v;
    int result = 0;

    /* Выделяем массив указателей на входные файлы группы. */
    in = (FILE **)calloc((size_t)group_k, sizeof(FILE *));
    if (in == NULL) {
        return -1;
    }

    /* Открываем каждый run-файл из текущей группы для чтения. */
    for (i = 0; i < group_k; i++) {
        in[i] = fopen(run_paths[first + i], "rb");
        if (in[i] == NULL) {
            /* При ошибке закрываем уже открытые файлы. */
            while (--i >= 0) {
                fclose(in[i]);
            }
            free(in);
            return -1;
        }
    }

    /* Открываем выходной файл, куда будет записан результат слияния. */
    out = fopen(out_path, "wb");
    if (out == NULL) {
        for (i = 0; i < group_k; i++) {
            fclose(in[i]);
        }
        free(in);
        return -1;
    }

    /* Куча хранит по одному текущему элементу из каждого входного файла. */
    heap = (HeapNode *)malloc((size_t)group_k * sizeof(HeapNode));
    if (heap == NULL) {
        fclose(out);
        for (i = 0; i < group_k; i++) {
            fclose(in[i]);
        }
        free(in);
        return -1;
    }

    /* Начально заполняем кучу первыми элементами каждого файла. */
    heap_size = 0;
    for (i = 0; i < group_k; i++) {
        if (fread(&v, sizeof(int), 1, in[i]) == 1) {
            HeapNode node;
            node.value = v;
            node.file_idx = i;
            heap[heap_size++] = node;
        }
    }

    /* Строит min-heap из неупорядоченного массива узлов. */
    for (i = heap_size / 2 - 1; i >= 0; i--) {
        heap_sift_down(heap, heap_size, i);
    }

    /* Выполняем k-путевое слияние, пока в куче есть элементы. */
    while (heap_size > 0) {
        HeapNode min = heap_pop(heap, &heap_size); /* Берём минимальное доступное значение. */
        if (fwrite(&min.value, sizeof(int), 1, out) != 1) {
            result = -1;
            break;
        }
        /* Читаем следующий элемент из того же файла, откуда был взят минимум. */
        if (fread(&v, sizeof(int), 1, in[min.file_idx]) == 1) {
            HeapNode next;
            next.value = v;
            next.file_idx = min.file_idx;
            heap_push(heap, &heap_size, next);
        }
    }

    /* Освобождаем память и закрываем все файлы группы. */
    free(heap);
    for (i = 0; i < group_k; i++) {
        fclose(in[i]);
    }
    fclose(out);
    free(in);

    /* Если слияние завершилось ошибкой, удаляем неполный выходной файл. */
    if (result != 0) {
        remove(out_path);
    }
    return result;
}

/* Освобождает список run-файлов и при необходимости удаляет сами файлы с диска. */
static void free_runs(char **runs, size_t count, int delete_files) {
    size_t i;
    if (runs == NULL) {
        return;
    }
    /* Проходим по всем сохранённым путям временных файлов. */
    for (i = 0; i < count; i++) {
        if (runs[i] != NULL) {
            if (delete_files) {
                remove(runs[i]); /* Удаляем временный файл, если это требуется. */
            }
            free(runs[i]); /* Освобождаем строку с именем файла. */
        }
    }
    free(runs); /* Освобождаем массив указателей. */
}

/* Выполняет внешнюю k-путевую сортировку слиянием для бинарного файла с int. */
int external_kway_sort(const char *input_path, const char *output_path, size_t run_size, int k) {
    FILE *fin;
    int *buffer;
    char **run_paths;
    size_t run_count;
    size_t run_cap;
    size_t read_n;
    int pass;
    int ok;

    /* Проверяем обязательные пути входного и выходного файлов. */
    if (input_path == NULL || output_path == NULL) {
        return -1;
    }
    /* Минимальное число путей слияния равно двум. */
    if (k < 2) {
        k = 2;
    }
    /* Не даём размеру серии стать слишком маленьким. */
    if (run_size < 16) {
        run_size = 16;
    }

    /* Открываем входной бинарный файл для чтения. */
    fin = fopen(input_path, "rb");
    if (fin == NULL) {
        return -1;
    }

    /* Буфер используется для чтения и сортировки одной серии в памяти. */
    buffer = (int *)malloc(run_size * sizeof(int));
    if (buffer == NULL) {
        fclose(fin);
        return -1;
    }

    /* Массив run_paths хранит имена всех временных отсортированных серий. */
    run_cap = 16;
    run_paths = (char **)malloc(run_cap * sizeof(char *));
    if (run_paths == NULL) {
        free(buffer);
        fclose(fin);
        return -1;
    }
    run_count = 0;

    /* Фаза 1: читаем входной файл блоками и формируем отсортированные серии. */
    while ((read_n = fread(buffer, sizeof(int), run_size, fin)) > 0) {
        char *run_name;
        FILE *frun;

        /* Сортируем прочитанную серию в памяти быстрым алгоритмом сортировки. */
        quicksort(buffer, 0, (int)read_n - 1);

        /* При необходимости увеличиваем массив путей к временным файлам. */
        if (run_count >= run_cap) {
            size_t new_cap = run_cap * 2;
            char **tmp = (char **)realloc(run_paths, new_cap * sizeof(char *));
            if (tmp == NULL) {
                free_runs(run_paths, run_count, 1);
                free(buffer);
                fclose(fin);
                return -1;
            }
            run_paths = tmp;
            run_cap = new_cap;
        }

        /* Выделяем память под имя очередного временного run-файла. */
        run_name = (char *)malloc(64);
        if (run_name == NULL) {
            free_runs(run_paths, run_count, 1);
            free(buffer);
            fclose(fin);
            return -1;
        }
        /* Формируем имя временного файла для текущей отсортированной серии. */
        snprintf(run_name, 64, "run_%zu.tmp", run_count);

        /* Записываем отсортированную серию во временный файл. */
        frun = fopen(run_name, "wb");
        if (frun == NULL) {
            free(run_name);
            free_runs(run_paths, run_count, 1);
            free(buffer);
            fclose(fin);
            return -1;
        }
        fwrite(buffer, sizeof(int), read_n, frun);
        fclose(frun);

        /* Сохраняем путь созданного run-файла в массиве. */
        run_paths[run_count] = run_name;
        run_count++;
    }

    /* Входной файл и буфер больше не нужны после формирования серий. */
    fclose(fin);
    free(buffer);

    /* Если входной файл пустой, создаём пустой выходной файл. */
    if (run_count == 0) {
        FILE *fout;
        free(run_paths);
        fout = fopen(output_path, "wb");
        if (fout != NULL) {
            fclose(fout);
        }
        return 0;
    }

    /* Если создана только одна серия, её можно сразу сделать результатом. */
    if (run_count == 1) {
        remove(output_path);
        if (rename(run_paths[0], output_path) != 0) {
            /* Если rename не сработал, копируем данные вручную. */
            FILE *src = fopen(run_paths[0], "rb");
            FILE *dst = fopen(output_path, "wb");
            if (src && dst) {
                char copy_buf[8192];
                size_t n;
                /* Копируем содержимое временного файла блоками байтов. */
                while ((n = fread(copy_buf, 1, sizeof(copy_buf), src)) > 0) {
                    fwrite(copy_buf, 1, n, dst);
                }
            }
            if (src) fclose(src);
            if (dst) fclose(dst);
            remove(run_paths[0]);
        }
        free(run_paths[0]);
        free(run_paths);
        return 0;
    }

    /* Фаза 2: многопроходное k-путевое слияние временных серий. */
    pass = 0;
    ok = 1;
    while (run_count > 1 && ok) {
        size_t new_run_count = 0;
        size_t new_cap = (run_count + (size_t)k - 1) / (size_t)k + 4;
        char **new_runs;
        size_t i;

        /* Новый массив будет хранить файлы, полученные на текущем проходе слияния. */
        new_runs = (char **)malloc(new_cap * sizeof(char *));
        if (new_runs == NULL) {
            ok = 0;
            break;
        }

        /* Объединяем старые серии группами по k файлов. */
        for (i = 0; i < run_count; i += (size_t)k) {
            size_t remaining = run_count - i;
            int group_k = (remaining < (size_t)k) ? (int)remaining : k;
            char out_name[128];
            char *out_dup;
            int j;
            int merge_res;

            /* Формируем имя нового временного файла текущего прохода. */
            snprintf(out_name, sizeof(out_name), "merge_p%d_%zu.tmp", pass, new_run_count);
            merge_res = merge_run_group(run_paths, (int)i, group_k, out_name);

            if (merge_res != 0) {
                /* При ошибке слияния удаляем уже созданные файлы этого прохода. */
                free_runs(new_runs, new_run_count, 1);
                ok = 0;
                break;
            }

            /* Копируем имя нового run-файла в динамическую память. */
            out_dup = (char *)malloc(strlen(out_name) + 1);
            if (out_dup == NULL) {
                remove(out_name);
                free_runs(new_runs, new_run_count, 1);
                ok = 0;
                break;
            }
            strcpy(out_dup, out_name);
            new_runs[new_run_count] = out_dup;
            new_run_count++;

            /* Удаляем старые run-файлы, которые уже вошли в результат слияния. */
            for (j = 0; j < group_k; j++) {
                remove(run_paths[i + (size_t)j]);
                free(run_paths[i + (size_t)j]);
                run_paths[i + (size_t)j] = NULL;
            }
        }

        /* Старый список путей больше не нужен после прохода слияния. */
        free(run_paths);
        if (!ok) {
            /* new_runs уже очищен в месте возникновения ошибки. */
            return -1;
        }

        /* Переходим к следующему проходу, где новые серии становятся текущими. */
        run_paths = new_runs;
        run_count = new_run_count;
        pass++;
    }

    /* При ошибке удаляем оставшиеся временные файлы. */
    if (!ok) {
        free_runs(run_paths, run_count, 1);
        return -1;
    }

    /* Итог сортировки - единственный оставшийся run-файл. */
    if (run_count == 1) {
        remove(output_path);
        rename(run_paths[0], output_path);
        free(run_paths[0]);
        free(run_paths);
        return 0;
    }

    /* Сюда программа попасть не должна, но на всякий случай очищаем временные файлы. */
    free_runs(run_paths, run_count, 1);
    return -1;
}
