/* estalloc_churn_test.c -- a program whose garbage outgrows a fixed pool
 * before its collection budgets are reached must collect, not die.
 *
 * Linked against the "churn" generated program (sp_prog_entry): it builds
 * about 4 MB of short-lived strings and keeps a few, in a 2 MB pool (the
 * collector's mark stack alone takes 512 KB of it at the default
 * SP_GC_MARK_STACK_MAX).
 *
 *   C1: heap_limit unset, both budgets set to the pool's size, so no
 *       automatic collection runs before the pool is full. The string
 *       allocation that does not fit collects everything and asks again
 *       (sp_gc_alloc_or_collect) instead of ending in sp_oom_die.
 *   C2: heap_limit = the pool, budgets at pool/16: the budgets and the
 *       old-string gate stay at or below pool/8 and the program runs on
 *       its automatic collections.
 *
 * Each case runs in a child; the parent checks it exited 0. */
#include "sp_gc.h"
#include "estalloc/estalloc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

int sp_prog_entry(void);           /* generated "churn" program */

static void *est_alloc_hook(void *ud, size_t n)            { return est_calloc((ESTALLOC*)ud, 1u, (unsigned)n); }
static void *est_realloc_hook(void *ud, void *p, size_t n) { return est_realloc((ESTALLOC*)ud, p, (unsigned)n); }
static void  est_free_hook(void *ud, void *p)              { est_free((ESTALLOC*)ud, p); }

static _Alignas(16) unsigned char pool[2 * 1024 * 1024];

static int run_case(const char *name, size_t threshold, size_t heap_limit) {
  pid_t pid = fork();
  if (pid == 0) {
    ESTALLOC *e = est_init(pool, sizeof pool);
    sp_instance_config cfg; memset(&cfg, 0, sizeof cfg);
    cfg.mem_ud = e; cfg.alloc = est_alloc_hook; cfg.realloc_fn = est_realloc_hook; cfg.dealloc = est_free_hook;
    cfg.root_stack_entries = 1024;   /* the default 64K entries would not fit the pool */
    cfg.gc_threshold = threshold;
    cfg.str_threshold = threshold;
    cfg.heap_limit = heap_limit;
    sp_ctx *c = sp_instance_create(&cfg);
    if (!c) _exit(2);
    sp_ctx_set_current(c);
    sp_prog_entry();
    _exit(0);
  }
  int st; waitpid(pid, &st, 0);
  if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
    fprintf(stderr, "estalloc_churn_test %s: PASS\n", name);
    return 0;
  }
  fprintf(stderr, "FAIL: estalloc_churn_test %s: child %s %d\n", name,
          WIFEXITED(st) ? "exited" : "died by signal",
          WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st));
  return 1;
}

int main(void) {
  int fail = 0;
  fail |= run_case("C1 (collect before out of memory)", sizeof pool, 0);
  fail |= run_case("C2 (budgets capped at heap_limit/8)", sizeof pool / 16, sizeof pool);
  return fail;
}
