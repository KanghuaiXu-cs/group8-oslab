#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <assert.h>

void
wakeup_proc(struct proc_struct *proc) {
    assert(proc->state != PROC_ZOMBIE && proc->state != PROC_RUNNABLE);
    proc->state = PROC_RUNNABLE;
    // 唤醒已经结束本轮等待。清掉 WT_CHILD 等标志，供下一次阻塞重新登记。
    proc->wait_state = 0;
}

//LAB4 function3 2510789
/* schedule - 选一个可运行的线程并把 CPU 交给它
 *
 * 分三步：
 *   1. 关中断（选线程 + 切页表 + 切上下文必须原子完成）
 *   2. 从 proc_list 里轮转地找第一个 PROC_RUNNABLE 的线程；找不到就退回 idleproc
 *   3. 调用 proc_run() 真正切换，然后恢复中断
 *
 * 为什么必须关中断：如果选完线程之后、真正切换之前来了一次时钟中断，
 * 中断里的 schedule() 可能又改掉 current 或触发另一次切换，
 * 导致 current 与实际在跑的现场不一致。 */
void
schedule(void) {
    bool intr_flag;
    list_entry_t *le, *last;
    struct proc_struct *next = NULL;

    local_intr_save(intr_flag);
    {
        /* 本次调度请求已经处理，先清标志，
         * 否则刚切回来又会立刻被调度出去，形成“空转” */
        current->need_resched = 0;

        /* 从“当前线程的下一个位置”开始找，实现轮转（round-robin）。
         * idleproc 不在 proc_list 里（它是直接复用启动现场的），
         * 所以当前是 idleproc 时，从表头开始找。 */
        last = (current == idleproc) ? &proc_list : &(current->list_link);
        le = last;
        do {
            if ((le = list_next(le)) != &proc_list) {
                next = le2proc(le, list_link); /* 链表节点 → PCB */
                if (next->state == PROC_RUNNABLE) {
                    break; /* 找到一个可运行的，就用它 */
                }
            }
        } while (le != last); /* 转一圈回到起点就停 */

        /* 一个可运行线程都没有（或者找到的那个状态已变）就退回 idleproc。
         * idleproc 永远可运行，保证系统不会“没有线程可跑”。 */
        if (next == NULL || next->state != PROC_RUNNABLE) {
            next = idleproc;
        }

        next->runs++;          /* 统计该线程被调度的次数 */
        if (next != current) {
            proc_run(next);    /* 真正切换：改 current、切页表、switch_to */
        }
    }
    local_intr_restore(intr_flag);
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 13 (1 lines)
// |//LAB4 function3 2510789|
// source line 14 (10 lines)
// |/* schedule - 选一个可运行的线程并把 CPU 交给它|
// | *|
// | * 分三步：|
// | *   1. 关中断（选线程 + 切页表 + 切上下文必须原子完成）|
// | *   2. 从 proc_list 里轮转地找第一个 PROC_RUNNABLE 的线程；找不到就退回 idleproc|
// | *   3. 调用 proc_run() 真正切换，然后恢复中断|
// | *|
// | * 为什么必须关中断：如果选完线程之后、真正切换之前来了一次时钟中断，|
// | * 中断里的 schedule() 可能又改掉 current 或触发另一次切换，|
// | * 导致 current 与实际在跑的现场不一致。 */|
// source line 32 (2 lines)
// |        /* 本次调度请求已经处理，先清标志，|
// |         * 否则刚切回来又会立刻被调度出去，形成“空转” */|
// source line 36 (3 lines)
// |        /* 从“当前线程的下一个位置”开始找，实现轮转（round-robin）。|
// |         * idleproc 不在 proc_list 里（它是直接复用启动现场的），|
// |         * 所以当前是 idleproc 时，从表头开始找。 */|
// source line 43 (1 lines)
// |/* 链表节点 → PCB */|
// source line 45 (1 lines)
// |/* 找到一个可运行的，就用它 */|
// source line 48 (1 lines)
// |/* 转一圈回到起点就停 */|
// source line 50 (2 lines)
// |        /* 一个可运行线程都没有（或者找到的那个状态已变）就退回 idleproc。|
// |         * idleproc 永远可运行，保证系统不会“没有线程可跑”。 */|
// source line 56 (1 lines)
// |/* 统计该线程被调度的次数 */|
// source line 58 (1 lines)
// |/* 真正切换：改 current、切页表、switch_to */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 14 (1 lines)
// |//LAB4 function3 2510789|
// source line 15 (10 lines)
// |/* schedule - 选一个可运行的线程并把 CPU 交给它|
// | *|
// | * 分三步：|
// | *   1. 关中断（选线程 + 切页表 + 切上下文必须原子完成）|
// | *   2. 从 proc_list 里轮转地找第一个 PROC_RUNNABLE 的线程；找不到就退回 idleproc|
// | *   3. 调用 proc_run() 真正切换，然后恢复中断|
// | *|
// | * 为什么必须关中断：如果选完线程之后、真正切换之前来了一次时钟中断，|
// | * 中断里的 schedule() 可能又改掉 current 或触发另一次切换，|
// | * 导致 current 与实际在跑的现场不一致。 */|
// source line 33 (2 lines)
// |        /* 本次调度请求已经处理，先清标志，|
// |         * 否则刚切回来又会立刻被调度出去，形成“空转” */|
// source line 37 (3 lines)
// |        /* 从“当前线程的下一个位置”开始找，实现轮转（round-robin）。|
// |         * idleproc 不在 proc_list 里（它是直接复用启动现场的），|
// |         * 所以当前是 idleproc 时，从表头开始找。 */|
// source line 44 (1 lines)
// |/* 链表节点 → PCB */|
// source line 46 (1 lines)
// |/* 找到一个可运行的，就用它 */|
// source line 49 (1 lines)
// |/* 转一圈回到起点就停 */|
// source line 51 (2 lines)
// |        /* 一个可运行线程都没有（或者找到的那个状态已变）就退回 idleproc。|
// |         * idleproc 永远可运行，保证系统不会“没有线程可跑”。 */|
// source line 57 (1 lines)
// |/* 统计该线程被调度的次数 */|
// source line 59 (1 lines)
// |/* 真正切换：改 current、切页表、switch_to */|
// END ARCHIVE COMMENTS lab5(2).zip
