#include "types.h"
#include "stat.h"
#include "user.h"
#include "fs.h"

int
main(void)
{
  int pid, r, uid;

  uid = getuid();
  printf(1, "initial uid=%d\n", uid);

  r = setuid(-1);
  printf(1, "setuid(-1) r=%d uid=%d\n", r, getuid());

  r = setuid(65536);
  printf(1, "setuid(65536) r=%d uid=%d\n", r, getuid());

  r = setuid(65535);
  uid = getuid();
  printf(1, "setuid(65535) r=%d uid=%d\n", r, uid);

  r = setuid(123);
  uid = getuid();
  printf(1, "setuid(123) r=%d uid=%d\n", r, uid);

  r = setuid(0);
  uid = getuid();
  printf(1, "setuid(0) from uid 123 r=%d uid=%d\n", r, uid);

  r = chmod("console", PROT_R | PROT_W);
  printf(1, "console chmod r=%d\n", r);

  r = setuid(123);
  uid = getuid();
  printf(1, "setuid(123) r=%d uid=%d\n", r, uid);

  pid = fork();
  if(pid < 0) {
    printf(1, "fork failed\n");
  } else if(pid == 0) {
    uid = getuid();
    printf(1, "child inherited uid=%d\n", uid);

    r = setuid(456);
    uid = getuid();
    printf(1, "child setuid(456) r=%d uid=%d\n", r, uid);
  } else {
    wait();
  }

  exit();
}