#include "types.h"
#include "fs.h"
#include "sched.h"
#include "stat.h"
#include "user.h"
#include "benchreport.h"

#define NTASKS 64
#define NBENCHMARKS 4
#define NARGS 4
#define WORKLOAD_PRIORITY 42

static char *init_tasks[NBENCHMARKS][NARGS] = {
  { "mmult", "0" },
  { "compress", "compress" },
  { "ping", "0", "0" },
  { "networkd", "0", "0" },
};

struct task {
  char *args[NARGS];
  int latency;
};

#define B(...) { { __VA_ARGS__ }, 0 }
#define L(...) { { __VA_ARGS__ }, 1 }

// The original mixed workload, with one scheduled arrival per tick.
static struct task mixed_tasks[] = {
  L("networkd", "20", "20"), L("networkd", "10", "40"),
  B("mmult", "368"),         L("ping", "16", "26"),
  B("mmult", "232"),         B("mmult", "296"),
  L("mmult", "80"),          B("mmult", "304"),
  B("compress", "compress"), B("mmult", "216"),
  L("ping", "20", "28"),     L("ping", "8", "22"),
  L("mmult", "24"),          B("compress", "sh"),
  B("mmult", "312"),         B("mmult", "344"),
  L("mmult", "56"),          B("mmult", "136"),
  B("mmult", "200"),         B("compress", "workload"),
  B("mmult", "240"),         B("mmult", "336"),
  B("mmult", "360"),         B("mmult", "224"),
  B("mmult", "104"),         L("mmult", "72"),
  L("mmult", "16"),          L("mmult", "96"),
  L("mmult", "48"),          B("mmult", "112"),
  L("mmult", "32"),          B("mmult", "248"),
  L("mmult", "88"),          L("mmult", "8"),
  B("compress", "mmult"),    B("mmult", "160"),
  B("mmult", "184"),         B("mmult", "208"),
  B("mmult", "144"),         B("mmult", "168"),
  B("mmult", "120"),         B("mmult", "152"),
  B("mmult", "128"),         L("ping", "4", "20"),
  L("ping", "12", "24"),     B("mmult", "256"),
  B("mmult", "192"),         B("compress", "compress"),
  B("mmult", "280"),         B("mmult", "320"),
  L("mmult", "40"),          B("mmult", "176"),
  L("ping", "28", "32"),     B("mmult", "264"),
  L("ping", "24", "30"),     L("mmult", "64"),
  B("mmult", "272"),         B("mmult", "328"),
  L("ping", "32", "34"),     B("compress", "workload"),
  B("mmult", "352"),         B("compress", "ping"),
  B("mmult", "288"),         B("compress", "sh"),
};

_Static_assert(sizeof(mixed_tasks) / sizeof(mixed_tasks[0]) == NTASKS,
               "expected 64 public jobs");
// The launcher drains the pipe after launching all jobs. Every report must fit.
_Static_assert(NTASKS * sizeof(struct bench_record) <= 512,
               "public workload reports must fit in one xv6 pipe");

static int task_pids[NTASKS];
static uint launches[NTASKS], completions[NTASKS];
static int seen[NTASKS], reaped[NTASKS];

static int
task_index(int pid)
{
  int t;

  for(t = 0; t < NTASKS; t++)
    if(task_pids[t] == pid)
      return t;
  return -1;
}

static void
fail(char *message)
{
  printf(1, "BENCHFAIL %s\n", message);
  exit();
}

static void
fd_string(int fd, char *out)
{
  char tmp[16];
  int n = 0, i;
  do { tmp[n++] = '0' + fd % 10; fd /= 10; } while(fd);
  for(i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
  out[n] = 0;
}

static void
benchmark(void)
{
  int fds[2], t, i, n, pid, offset, got;
  uint start;
  char fdarg[16];
  struct bench_record record;

  if(setscheduler(getpid(), SCHED_OTHER, WORKLOAD_PRIORITY) < 0)
    fail("setscheduler failed");
  if(pipe(fds) < 0)
    fail("pipe failed");
  fd_string(fds[1], fdarg);

  start = uptime();
  for(t = 0; t < NTASKS; t++){
    struct task *task = &mixed_tasks[t];
    char *args[NARGS + 2];
    int wait_ticks = (int)(start + t - (uint)uptime());

    if(wait_ticks > 0 && sleep(wait_ticks) < 0)
      fail("sleep failed");
    args[0] = task->args[0];
    args[1] = "--benchreport";
    args[2] = fdarg;
    for(i = 1; task->args[i]; i++)
      args[i + 2] = task->args[i];
    args[i + 2] = 0;

    launches[t] = uptime();
    pid = fork();
    if(pid < 0)
      fail("fork failed");
    if(pid == 0){
      close(fds[0]);
      if(setscheduler(getpid(), SCHED_OTHER, 0) < 0)
        fail("setscheduler failed");
      exec(args[0], args);
      fail("exec failed");
    }
    task_pids[t] = pid;
  }

  close(fds[1]);
  offset = 0;
  while((got = read(fds[0], (char*)&record + offset, sizeof(record) - offset)) > 0){
    offset += got;
    if(offset == sizeof(record)){
      t = task_index(record.pid);
      if(t < 0 || seen[t])
        fail("unknown or duplicate completion");
      seen[t] = 1;
      completions[t] = record.complete;
      offset = 0;
    }
  }
  if(got < 0 || offset)
    fail("invalid completion record");
  close(fds[0]);

  for(n = 0; n < NTASKS; n++){
    t = task_index(wait());
    if(t < 0 || reaped[t])
      fail("invalid child reaped");
    reaped[t] = 1;
  }
  for(t = 0; t < NTASKS; t++)
    if(!seen[t])
      fail("missing completion");

  printf(1, "RUN version=2 timing=userspace-uptime policy=student_scheduler workload=mixed start=%d tasks=%d\n",
         start, NTASKS);
  for(t = 0; t < NTASKS; t++)
    printf(1, "STAT version=2 policy=student_scheduler workload=mixed pid=%d idx=%d arrival=%d launch=%d complete=%d task=%s class=%s prio=0\n",
           task_pids[t], t, t, launches[t], completions[t], mixed_tasks[t].args[0],
           mixed_tasks[t].latency ? "latency" : "batch");
}

static void
warmup_tasks(void)
{
  for(int n = 0; n < NBENCHMARKS; n++){
    int pid = fork();

    if(pid < 0)
      fail("warmup fork failed");
    if(pid == 0){
      exec(init_tasks[n][0], init_tasks[n]);
      fail("warmup exec failed");
    }
    if(wait() != pid)
      fail("warmup wait failed");
  }
}

int
main(int argc, char *argv[])
{
  uint start, end;

  if(argc != 1){
    printf(2, "Usage: workload\n");
    exit();
  }
  warmup_tasks();
  start = uptime();
  benchmark();
  end = uptime();
  printf(1, "student_scheduler mixed total time ticks: %d\n", end - start);
  exit();
}
