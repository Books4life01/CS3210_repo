#include "types.h"
#include "stat.h"
#include "user.h"
#include "benchreport.h"

static int report_fd = -1;
static int owner;
static int reported;

void
bench_init(int *argc, char **argv)
{
  int i;
  char *p;
  if(*argc < 2 || strcmp(argv[1], "--benchreport") != 0)
    return;
  if(*argc < 3 || !argv[2][0]){
    printf(2, "BENCHFAIL invalid report descriptor\n");
    exit();
  }
  for(p = argv[2]; *p; p++)
    if(*p < '0' || *p > '9'){
      printf(2, "BENCHFAIL invalid report descriptor\n");
      exit();
    }
  report_fd = atoi(argv[2]);
  owner = getpid();
  for(i = 1; i + 2 <= *argc; i++)
    argv[i] = argv[i + 2];
  *argc -= 2;
}

void
bench_complete(void)
{
  struct bench_record record;
  if(report_fd < 0 || getpid() != owner)
    return;
  if(reported){
    printf(2, "BENCHFAIL duplicate completion\n");
    exit();
  }
  reported = 1;
  record.pid = owner;
  record.complete = uptime();
  if(write(report_fd, &record, sizeof(record)) != sizeof(record)){
    printf(2, "BENCHFAIL report write failed\n");
    exit();
  }
}
