#pragma once

#define TIMER_BEGIN { \
                        struct timespec start, end; \
                        clock_gettime(CLOCK_MONOTONIC, &start);

#define TIMER_END(s)    clock_gettime(CLOCK_MONOTONIC, &end); \
                        double ms = (end.tv_sec - start.tv_sec) * 1000 + (double)(end.tv_nsec - start.tv_nsec) / 1000000; \
                        fprintf(stderr, s ": %fms\n", ms); \
                    }
