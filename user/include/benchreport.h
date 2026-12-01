#ifndef BENCHREPORT_H
#define BENCHREPORT_H

struct bench_record { int pid; unsigned int complete; };
typedef char bench_record_size_check[sizeof(struct bench_record) == 8 ? 1 : -1];
void bench_init(int *argc, char **argv);
void bench_complete(void);

#endif
