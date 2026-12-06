#include <vmm.h>
#include <sync.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <error.h>
#include <pmm.h>
#include <riscv.h>
#include <kmalloc.h>

// 缺页次数，供 vmm/调试观察
volatile unsigned int pgfault_num = 0;

/*
  vmm design include two parts: mm_struct (mm) & vma_struct (vma)
  mm is the memory manager for the set of continuous virtual memory
  area which have the same PDT. vma is a continuous virtual memory area.
  There a linear link list for vma & a redblack link list for vma in mm.
---------------
  mm related functions:
   golbal functions
     struct mm_struct * mm_create(void)
     void mm_destroy(struct mm_struct *mm)
     int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr)
--------------
  vma related functions:
   global functions
     struct vma_struct * vma_create (uintptr_t vm_start, uintptr_t vm_end,...)
     void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma)
     struct vma_struct * find_vma(struct mm_struct *mm, uintptr_t addr)
   local functions
     inline void check_vma_overlap(struct vma_struct *prev, struct vma_struct *next)
---------------
   check correctness functions
     void check_vmm(void);
     void check_vma_struct(void);
     void check_pgfault(void);
*/

static void check_vmm(void);
static void check_vma_struct(void);

// mm_create -  alloc a mm_struct & initialize it.
struct mm_struct *
mm_create(void)
{
    struct mm_struct *mm = kmalloc(sizeof(struct mm_struct));

    if (mm != NULL)
    {
        list_init(&(mm->mmap_list));
        mm->mmap_cache = NULL;
        mm->pgdir = NULL;
        mm->map_count = 0;

        mm->sm_priv = NULL;

        set_mm_count(mm, 0);
        lock_init(&(mm->mm_lock));
    }
    return mm;
}

// vma_create - alloc a vma_struct & initialize it. (addr range: vm_start~vm_end)
struct vma_struct *
vma_create(uintptr_t vm_start, uintptr_t vm_end, uint32_t vm_flags)
{
    struct vma_struct *vma = kmalloc(sizeof(struct vma_struct));

    if (vma != NULL)
    {
        vma->vm_start = vm_start;
        vma->vm_end = vm_end;
        vma->vm_flags = vm_flags;
    }
    return vma;
}

// find_vma 查找包含 addr 的左闭右开区间 [vm_start, vm_end)。
// mmap_cache 缓存上次命中的 VMA。同一区间内再次查找时可直接返回，
// 例如先查数据区的 0x803100，再查同区的 0x803200；访问另一段则遍历链表。
struct vma_struct *
find_vma(struct mm_struct *mm, uintptr_t addr)
{
    struct vma_struct *vma = NULL;
    if (mm != NULL)
    {
        vma = mm->mmap_cache;
        if (!(vma != NULL && vma->vm_start <= addr && vma->vm_end > addr))
        {
            bool found = 0;
            list_entry_t *list = &(mm->mmap_list), *le = list;
            while ((le = list_next(le)) != list)
            {
                vma = le2vma(le, list_link);
                if (vma->vm_start <= addr && addr < vma->vm_end)
                {
                    found = 1;
                    break;
                }
            }
            if (!found)
            {
                vma = NULL;
            }
        }
        if (vma != NULL)
        {
            mm->mmap_cache = vma;
        }
    }
    return vma;
}

// check_vma_overlap - check if vma1 overlaps vma2 ?
static inline void
check_vma_overlap(struct vma_struct *prev, struct vma_struct *next)
{
    assert(prev->vm_start < prev->vm_end);
    assert(prev->vm_end <= next->vm_start);
    assert(next->vm_start < next->vm_end);
}

// insert_vma_struct -insert vma in mm's list link
void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma)
{
    assert(vma->vm_start < vma->vm_end);
    list_entry_t *list = &(mm->mmap_list);
    list_entry_t *le_prev = list, *le_next;

    list_entry_t *le = list;
    while ((le = list_next(le)) != list)
    {
        struct vma_struct *mmap_prev = le2vma(le, list_link);
        if (mmap_prev->vm_start > vma->vm_start)
        {
            break;
        }
        le_prev = le;
    }

    le_next = list_next(le_prev);

    /* check overlap */
    if (le_prev != list)
    {
        check_vma_overlap(le2vma(le_prev, list_link), vma);
    }
    if (le_next != list)
    {
        check_vma_overlap(vma, le2vma(le_next, list_link));
    }

    vma->vm_mm = mm;
    list_add_after(le_prev, &(vma->list_link));

    mm->map_count++;
}

// mm_destroy - free mm and mm internal fields
void mm_destroy(struct mm_struct *mm)
{
    assert(mm_count(mm) == 0);

    list_entry_t *list = &(mm->mmap_list), *le;
    while ((le = list_next(list)) != list)
    {
        list_del(le);
        kfree(le2vma(le, list_link)); // kfree vma
    }
    kfree(mm); // kfree mm
    mm = NULL;
}

int mm_map(struct mm_struct *mm, uintptr_t addr, size_t len, uint32_t vm_flags,
           struct vma_struct **vma_store)
{
    uintptr_t start = ROUNDDOWN(addr, PGSIZE), end = ROUNDUP(addr + len, PGSIZE);
    if (!USER_ACCESS(start, end))
    {
        return -E_INVAL;
    }

    assert(mm != NULL);

    int ret = -E_INVAL;

    list_entry_t *list = &mm->mmap_list;
    for (list_entry_t *entry = list_next(list); entry != list; entry = list_next(entry))
    {
        struct vma_struct *existing = le2vma(entry, list_link);
        if (start < existing->vm_end && existing->vm_start < end)
        {
            return -E_INVAL;
        }
    }
    struct vma_struct *vma;
    ret = -E_NO_MEM;

    if ((vma = vma_create(start, end, vm_flags)) == NULL)
    {
        goto out;
    }
    insert_vma_struct(mm, vma);
    if (vma_store != NULL)
    {
        *vma_store = vma;
    }
    ret = 0;

out:
    return ret;
}

//lab5 function3 2510538

/*
 * dup_mmap 把父进程 from 的 VMA 区间和权限复制给子进程 to。
 * VMA 登记允许访问的地址范围，PTE 记录当前虚拟页对应的物理页。
 * vma_create 复制左闭右开的地址区间和 vm_flags，insert_vma_struct
 * 按 vm_start 排序并检查相邻区间。copy_range 再处理该区间的有效 PTE。
 * list 和 le 用来遍历父 VMA 链表，nvma 是新建的子 VMA。
 */
int dup_mmap(struct mm_struct *to, struct mm_struct *from)
{
    assert(to != NULL && from != NULL);
    list_entry_t *list = &(from->mmap_list), *le = list;

    while ((le = list_prev(le)) != list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        struct vma_struct *nvma = vma_create(vma->vm_start, vma->vm_end, vma->vm_flags);
        if (nvma == NULL)
        {
            return -E_NO_MEM;
        }

        insert_vma_struct(to, nvma);

        // Challenge 1：share=1 启用 COW。保留真正只读页的权限，只给原可写页加 COW 标记。
        bool share = 1;
        if (copy_range(to->pgdir, from->pgdir, vma->vm_start, vma->vm_end, share) != 0)
        {
            return -E_NO_MEM;
        }
    }
    return 0;
}

/*
 * do_pgfault 处理 mm 中 addr 的缺页。error_code 的 bit 1 区分写与读。
 * VMA 授权决定访问是否合法；PTE_COW 区分原可写的 COW 页与真正只读的页。
 *
 * 例如一页 A 起初只有父进程的一条映射。
 *   fork 后，父子 PTE 同指 A，W=0、COW=1、A.ref=2。
 *   子进程写 A 时触发缺页，内核复制为 B 并替换子 PTE。子页 B 可写，
 *   A.ref 从 2 变 1，B.ref 从 0 变 1，父 PTE 仍指向 A。
 *   父进程后来写 A 时，A 只有一条映射，清 COW 并恢复 W 即可复用 A。
 *
 * 引用偏高会让页无法回收，偏低会提前释放仍在使用的页。父页还保留 W，
 * 或更新 PTE 后继续用旧 TLB，都会破坏写隔离。成功时保留 EPC，
 * 回到用户态重试原访存指令。fork 失败时由 copy_mm 清理已建立的子映射。
 *
 * forktest 可检查批量创建与等待，exit 核对退出码，forktree 观察多层 fork。
 * cowtest 检查父子写隔离、惰性零页、退出码和回收后的内存基线。
 */
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr)
{
    struct vma_struct *vma = find_vma(mm, addr);
    bool write = (error_code & 2) != 0;
    pgfault_num++;
    // 先检查 VMA 授权和栈底守卫页，再分配页面或处理 COW。
    if (vma == NULL || addr < vma->vm_start ||
        !(vma->vm_flags & (write ? VM_WRITE : VM_READ)) ||
        ((vma->vm_flags & VM_STACK) && addr < vma->vm_start + PGSIZE))
    {
        return -E_INVAL;
    }

    // 用 VMA 权限生成新 PTE 的 U/R/W/X 位。
    uint32_t perm = PTE_U;
    if (vma->vm_flags & VM_READ) { perm |= PTE_R; }
    if (vma->vm_flags & VM_WRITE) { perm |= PTE_R | PTE_W; }
    if (vma->vm_flags & VM_EXEC) { perm |= PTE_X; }

    addr = ROUNDDOWN(addr, PGSIZE);
    // 先查询已有 PTE。合法区间首次访问时按需分配映射和清零。
    pte_t *ptep = get_pte(mm->pgdir, addr, 0);
    if (ptep == NULL || *ptep == 0)
    {
        struct Page *page = pgdir_alloc_page(mm->pgdir, addr, perm);
        if (page == NULL)
        {
            return -E_NO_MEM;
        }
        memset(page2kva(page), 0, PGSIZE);
        return 0;
    }

    // COW 只处理带 V/U/COW 标志且当前 W=0 的有效用户页上的写缺页。
    const pte_t cow = PTE_V | PTE_U | PTE_COW;
    if (!write || (*ptep & cow) != cow || (*ptep & PTE_W))
    {
        return -E_INVAL;
    }
    struct Page *page = pte2page(*ptep);
    // 只有当前 PTE 引用此页时，原地恢复写权限，并清掉对应地址的旧 TLB 项。
    if (page_ref(page) == 1)
    {
        *ptep = (*ptep & ~PTE_COW) | PTE_W;
        tlb_invalidate(mm->pgdir, addr);
        return 0;
    }

    // 还有其他 PTE 引用旧页。给当前写入者分配新页，保留其他映射看到的内容。
    struct Page *newpage = alloc_page();
    if (newpage == NULL)
    {
        return -E_NO_MEM;
    }
    // page2kva 提供内核可以访问的地址。复制整页后替换当前映射，
    // page_insert 更新新旧页的引用并刷新 TLB。
    memcpy(page2kva(newpage), page2kva(page), PGSIZE);
    int ret = page_insert(mm->pgdir, newpage, addr, perm);
    if (ret != 0)
    {
        // 安装新映射失败时归还新页。
        free_page(newpage);
    }
    return ret;
}



void exit_mmap(struct mm_struct *mm)
{
    assert(mm != NULL && mm_count(mm) == 0);
    pde_t *pgdir = mm->pgdir;
    list_entry_t *list = &(mm->mmap_list), *le = list;
    while ((le = list_next(le)) != list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        unmap_range(pgdir, vma->vm_start, vma->vm_end);
    }
    while ((le = list_next(le)) != list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        exit_range(pgdir, vma->vm_start, vma->vm_end);
    }
}

// Resolve only validated user pages, using the kernel's direct mapping for copying.
static bool copy_user_pages(struct mm_struct *mm, uintptr_t addr, void *buffer,
                            size_t len, bool to_user)
{
    const pte_t required = PTE_V | PTE_U | (to_user ? PTE_W : PTE_R);
    for (size_t copied = 0; copied < len;)
    {
        uintptr_t va = addr + copied;
        pte_t *pte = get_pte(mm->pgdir, va, 0);
        if (pte == NULL || (*pte & required) != required)
        {
            if (do_pgfault(mm, to_user ? 2 : 0, va) != 0)
            {
                return 0;
            }
            pte = get_pte(mm->pgdir, va, 0);
            if (pte == NULL || (*pte & required) != required)
            {
                return 0;
            }
        }
        size_t count = PGSIZE - PGOFF(va);
        if (count > len - copied)
        {
            count = len - copied;
        }
        char *page = (char *)page2kva(pte2page(*pte)) + PGOFF(va);
        char *kernel = (char *)buffer + copied;
        if (to_user)
        {
            memcpy(page, kernel, count);
        }
        else
        {
            memcpy(kernel, page, count);
        }
        copied += count;
    }
    return 1;
}

bool copy_from_user(struct mm_struct *mm, void *dst, const void *src, size_t len, bool writable)
{
    if (!user_mem_check(mm, (uintptr_t)src, len, writable))
    {
        return 0;
    }
    if (mm == NULL)
    {
        memcpy(dst, src, len);
        return 1;
    }
    return copy_user_pages(mm, (uintptr_t)src, dst, len, 0);
}

bool copy_to_user(struct mm_struct *mm, void *dst, const void *src, size_t len)
{
    if (!user_mem_check(mm, (uintptr_t)dst, len, 1))
    {
        return 0;
    }
    if (mm == NULL)
    {
        memcpy(dst, src, len);
        return 1;
    }
    return copy_user_pages(mm, (uintptr_t)dst, (void *)src, len, 1);
}

// vmm_init - initialize virtual memory management
//          - now just call check_vmm to check correctness of vmm
void vmm_init(void)
{
    check_vmm();
}

// check_vmm - check correctness of vmm
static void
check_vmm(void)
{
    // size_t nr_free_pages_store = nr_free_pages();

    check_vma_struct();
    // check_pgfault();

    cprintf("check_vmm() succeeded.\n");
}

static void
check_vma_struct(void)
{
    // size_t nr_free_pages_store = nr_free_pages();

    struct mm_struct *mm = mm_create();
    assert(mm != NULL);

    int step1 = 10, step2 = step1 * 10;

    int i;
    for (i = step1; i >= 1; i--)
    {
        struct vma_struct *vma = vma_create(i * 5, i * 5 + 2, 0);
        assert(vma != NULL);
        insert_vma_struct(mm, vma);
    }

    for (i = step1 + 1; i <= step2; i++)
    {
        struct vma_struct *vma = vma_create(i * 5, i * 5 + 2, 0);
        assert(vma != NULL);
        insert_vma_struct(mm, vma);
    }

    list_entry_t *le = list_next(&(mm->mmap_list));

    for (i = 1; i <= step2; i++)
    {
        assert(le != &(mm->mmap_list));
        struct vma_struct *mmap = le2vma(le, list_link);
        assert(mmap->vm_start == i * 5 && mmap->vm_end == i * 5 + 2);
        le = list_next(le);
    }

    for (i = 5; i <= 5 * step2; i += 5)
    {
        struct vma_struct *vma1 = find_vma(mm, i);
        assert(vma1 != NULL);
        struct vma_struct *vma2 = find_vma(mm, i + 1);
        assert(vma2 != NULL);
        struct vma_struct *vma3 = find_vma(mm, i + 2);
        assert(vma3 == NULL);
        struct vma_struct *vma4 = find_vma(mm, i + 3);
        assert(vma4 == NULL);
        struct vma_struct *vma5 = find_vma(mm, i + 4);
        assert(vma5 == NULL);

        assert(vma1->vm_start == i && vma1->vm_end == i + 2);
        assert(vma2->vm_start == i && vma2->vm_end == i + 2);
    }

    for (i = 4; i >= 0; i--)
    {
        struct vma_struct *vma_below_5 = find_vma(mm, i);
        if (vma_below_5 != NULL)
        {
            cprintf("vma_below_5: i %x, start %x, end %x\n", i, vma_below_5->vm_start, vma_below_5->vm_end);
        }
        assert(vma_below_5 == NULL);
    }

    mm_destroy(mm);

    cprintf("check_vma_struct() succeeded!\n");
}
bool user_mem_check(struct mm_struct *mm, uintptr_t addr, size_t len, bool write)
{
    if (mm != NULL)
    {
        if (!USER_ACCESS(addr, addr + len))
        {
            return 0;
        }
        struct vma_struct *vma;
        uintptr_t start = addr, end = addr + len;
        while (start < end)
        {
            if ((vma = find_vma(mm, start)) == NULL || start < vma->vm_start)
            {
                return 0;
            }
            if (!(vma->vm_flags & ((write) ? VM_WRITE : VM_READ)))
            {
                return 0;
            }
            if (vma->vm_flags & VM_STACK)
            {
                if (start < vma->vm_start + PGSIZE)
                { // check stack start & size
                    return 0;
                }
            }
            start = vma->vm_end;
        }
        return 1;
    }
    return KERN_ACCESS(addr, addr + len);
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 11 (1 lines)
// |// 缺页次数，供 vmm/调试观察|
// source line 14 (25 lines)
// |/*|
// |  vmm design include two parts: mm_struct (mm) & vma_struct (vma)|
// |  mm is the memory manager for the set of continuous virtual memory|
// |  area which have the same PDT. vma is a continuous virtual memory area.|
// |  There a linear link list for vma & a redblack link list for vma in mm.|
// |---------------|
// |  mm related functions:|
// |   golbal functions|
// |     struct mm_struct * mm_create(void)|
// |     void mm_destroy(struct mm_struct *mm)|
// |     int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr)|
// |--------------|
// |  vma related functions:|
// |   global functions|
// |     struct vma_struct * vma_create (uintptr_t vm_start, uintptr_t vm_end,...)|
// |     void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma)|
// |     struct vma_struct * find_vma(struct mm_struct *mm, uintptr_t addr)|
// |   local functions|
// |     inline void check_vma_overlap(struct vma_struct *prev, struct vma_struct *next)|
// |---------------|
// |   check correctness functions|
// |     void check_vmm(void);|
// |     void check_vma_struct(void);|
// |     void check_pgfault(void);|
// |*/|
// source line 43 (1 lines)
// |// mm_create -  alloc a mm_struct & initialize it.|
// source line 64 (1 lines)
// |// vma_create - alloc a vma_struct & initialize it. (addr range: vm_start~vm_end)|
// source line 79 (1 lines)
// |// find_vma - find a vma  (vma->vm_start <= addr <= vma_vm_end)|
// source line 113 (1 lines)
// |// check_vma_overlap - check if vma1 overlaps vma2 ?|
// source line 122 (1 lines)
// |// insert_vma_struct -insert vma in mm's list link|
// source line 142 (1 lines)
// |    /* check overlap */|
// source line 158 (1 lines)
// |// mm_destroy - free mm and mm internal fields|
// source line 167 (1 lines)
// |// kfree vma|
// source line 169 (1 lines)
// |// kfree mm|
// source line 208 (1 lines)
// |//lab5 function3 YOUR CODE |
// source line 210 (1 lines)
// |// dup_mmap - 复制 from 的 VMA 结构，并调用 copy_range 处理页表/页面|
// source line 227 (1 lines)
// |        // Challenge 1：COW 模式下共享物理页，父子都只读|
// source line 237 (1 lines)
// |// do_pgfault - 处理用户态缺页异常|
// source line 238 (1 lines)
// |// error_code 的 bit1 表示写缺页（1=写，0=读）；COW 需要区分读写。|
// source line 281 (1 lines)
// |        // 页本来就不存在：分配新页并建立映射|
// source line 291 (1 lines)
// |    // 页存在但写保护：COW 写缺页|
// source line 296 (1 lines)
// |        // 只有一个进程引用：直接恢复写权限，不需要复制|
// source line 305 (1 lines)
// |        // 多个进程共享：复制一页，建立新的可写映射，旧页引用计数减一|
// source line 365 (1 lines)
// |// vmm_init - initialize virtual memory management|
// source line 366 (1 lines)
// |//          - now just call check_vmm to check correctness of vmm|
// source line 372 (1 lines)
// |// check_vmm - check correctness of vmm|
// source line 376 (1 lines)
// |    // size_t nr_free_pages_store = nr_free_pages();|
// source line 379 (1 lines)
// |    // check_pgfault();|
// source line 387 (1 lines)
// |    // size_t nr_free_pages_store = nr_free_pages();|
// source line 473 (1 lines)
// |// check stack start & size|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 11 (1 lines)
// |// 缺页次数，供 vmm/调试观察|
// source line 14 (25 lines)
// |/*|
// |  vmm design include two parts: mm_struct (mm) & vma_struct (vma)|
// |  mm is the memory manager for the set of continuous virtual memory|
// |  area which have the same PDT. vma is a continuous virtual memory area.|
// |  There a linear link list for vma & a redblack link list for vma in mm.|
// |---------------|
// |  mm related functions:|
// |   golbal functions|
// |     struct mm_struct * mm_create(void)|
// |     void mm_destroy(struct mm_struct *mm)|
// |     int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr)|
// |--------------|
// |  vma related functions:|
// |   global functions|
// |     struct vma_struct * vma_create (uintptr_t vm_start, uintptr_t vm_end,...)|
// |     void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma)|
// |     struct vma_struct * find_vma(struct mm_struct *mm, uintptr_t addr)|
// |   local functions|
// |     inline void check_vma_overlap(struct vma_struct *prev, struct vma_struct *next)|
// |---------------|
// |   check correctness functions|
// |     void check_vmm(void);|
// |     void check_vma_struct(void);|
// |     void check_pgfault(void);|
// |*/|
// source line 43 (1 lines)
// |// mm_create -  alloc a mm_struct & initialize it.|
// source line 64 (1 lines)
// |// vma_create - alloc a vma_struct & initialize it. (addr range: vm_start~vm_end)|
// source line 79 (1 lines)
// |// find_vma - find a vma  (vma->vm_start <= addr <= vma_vm_end)|
// source line 113 (1 lines)
// |// check_vma_overlap - check if vma1 overlaps vma2 ?|
// source line 122 (1 lines)
// |// insert_vma_struct -insert vma in mm's list link|
// source line 142 (1 lines)
// |    /* check overlap */|
// source line 158 (1 lines)
// |// mm_destroy - free mm and mm internal fields|
// source line 167 (1 lines)
// |// kfree vma|
// source line 169 (1 lines)
// |// kfree mm|
// source line 213 (1 lines)
// |//lab5 function3 2510538|
// source line 215 (1 lines)
// |// dup_mmap - 复制 from 的 VMA 结构，并调用 copy_range 处理页表/页面|
// source line 216 (1 lines)
// |//to，子进程的mm；from，父进程的mm|
// source line 217 (4 lines)
// |/*list = &(from->mmap_list)：父 VMA 链表头；le：遍历指针；vma：父 VMA；nvma：新建的子 VMA；|
// |* vma_create(vm_start, vm_end, vm_flags)：创建 VMA，复制区间和权限；insert_vma_struct(to, nvma)：插入子进程有序链表；|
// |copy_range(to->pgdir, from->pgdir, start, end, share)：复制/共享页面；share = 1：启用 COW。|
// |*/|
// source line 223 (1 lines)
// |//遍历父VMA|
// source line 228 (1 lines)
// |//vm_flags：权限，地址范围是左闭右开|
// source line 233 (1 lines)
// |        //满足三个要求：顺序、不重叠、权限一致。vma_create 复制父 VMA 的 vm_start、vm_end、vm_flags，所以子进程的地址范围和权限与父进程一致；|
// source line 234 (1 lines)
// |        // insert_vma_struct 按 vm_start 把新 VMA 插入子进程的有序链表，并检查相邻 VMA 是否重叠，避免子进程出现非法或重叠的地址区间。|
// source line 237 (1 lines)
// |        // Challenge 1：COW 模式下共享物理页，父子都只读|
// source line 239 (1 lines)
// |//复制或共享页面。share=1时COW共享|
// source line 247 (1 lines)
// |// do_pgfault - 处理用户态缺页异常|
// source line 248 (1 lines)
// |// error_code 的 bit1 表示写缺页（1=写，0=读）；COW 需要区分读写。|
// source line 249 (2 lines)
// |/*mm：当前地址空间; error_code：bit1 表示写缺页; addr：触发缺页的虚拟地址。|
// |*/|
// source line 252 (25 lines)
// |/*完整演示一遍ref：|
// |* fork后：|
// |父 PTE ──► Frame A (ref=2, W=0, COW=1)|
// |子 PTE ──► Frame A (ref=2, W=0, COW=1)|
// ||
// |子进程写 A：|
// |CPU 发现子 PTE 的 W=0，触发写缺页；  do_pgfault 看 ref=2，知道还有父进程共享；|
// |alloc_page 得到 B；  memcpy(B, A)；  page_insert(子页表, B, 地址, 可写权限)： 子 PTE 从 A 改成 B；|
// |A 的 ref--，从 2 变 1；|
// |B 的 ref++，从 0 变 1；|
// |TLB 刷新；|
// |重新执行写指令，这次写 B。|
// |结果：|
// |父 PTE ──► A (ref=1, W=0, COW=1)|
// |子 PTE ──► B (ref=1, W=1, COW=0)|
// ||
// |父进程随后写 A：|
// |父 PTE W=0，触发缺页；|
// |ref=1，没有别人共享；|
// |直接清 COW、设 W；|
// |不分配新页。|
// |结果：|
// |父 PTE ──► A (ref=1, W=1, COW=0)|
// |子 PTE ──► B (ref=1, W=1, COW=0)|
// |*/|
// source line 278 (26 lines)
// |/*|
// |COW 为什么容易出 bug？|
// |最主要的原因：ref算错。|
// |父进程 fork 时，父 PTE 从“可写 A”改成“只读 A”；|
// |这仍然是同一条映射，不该增加 ref；|
// |如果无脑 page_ref_inc，A 的 ref 会从 1 变 2，再因子页插入变 3；|
// |这样 COW 会以为还有 3 个共享者，永远不恢复写权限/永远不释放。|
// ||
// |正确的 fork 后：|
// |父 PTE 还是 A，ref 不变；|
// |子 PTE 新增 A，ref++；|
// |总 ref=2。|
// ||
// |如果算错：|
// |ref 太大 → 最后一个进程退出也不释放，内存泄漏；|
// |ref 太小 → 页被提前释放，另一个进程访问悬空页，崩溃/数据损坏。|
// ||
// ||
// |其他可能犯的错误：|
// |只清子进程的 W：父进程还能写 A，子进程会看到父的修改，隔离失效。|
// |改 PTE 不刷 TLB：CPU 继续用旧翻译，COW 写缺页不触发。|
// |写缺页后 epc += 4：写指令没完成，必须重试同一条指令，不能像 ecall 那样跳过。|
// |把真正只读页当 COW：代码页 VMA 没有 VM_WRITE，不能复制成可写页。|
// |多个子进程时 ref==1 判断错：ref>1 必须复制，每个写者独立复制。|
// |失败路径留下半成品：copy_mm 要清掉已经建立的子 VMA/页表。|
// |*/|
// source line 307 (1 lines)
// |//找地址属于哪个 VMA|
// source line 309 (1 lines)
// |//pgfault_num：缺页计数。|
// source line 313 (1 lines)
// |//VM_WRITE：VMA 是否允许写；VM_STACK：是否栈；|
// source line 317 (1 lines)
// |    //根据flags生成新的PTE权限perm；|
// source line 324 (1 lines)
// |//get_pte(mm->pgdir, addr, 0)：查 PTE，查看当前页表项；|
// source line 325 (1 lines)
// |//PTE 不存在，pgdir_alloc_page：分配新页并建立映射；|
// source line 335 (1 lines)
// |    //COW 判定，PTE_COW、page_ref==1 时直接恢复 W|
// source line 336 (1 lines)
// |    /*必须是写缺页；必须是有效用户页；必须带 COW 标志；当前不能已经可写。*/|
// source line 337 (1 lines)
// |//PTE_COW：这个页是不是 COW 共享页；|是按位或，每个宏只占一个bit位，把他们拼在一起变成含有多个标志位的值|
// source line 338 (1 lines)
// |//这一行if判断的是：必须是写触发异常；当前PTE必须是合法（V）+用户态（U）+写时复制（COW）；PTE不能已经可写（可写的不该走COW）|
// source line 339 (1 lines)
// |        //任一条件不满足则返回无效参数|
// source line 346 (1 lines)
// |//page是当前缺页地址所映射的物理页的描述符|
// source line 347 (1 lines)
// |//page_ref(page)：物理页引用计数；也就是“现在有多少条 PTE 指向这个物理页”。|
// source line 348 (1 lines)
// |        //如果 page_ref(page) == 1，说明：当前只有这一条 PTE 指向这个物理页，没有别的进程、也没有别的虚拟地址在共享它。|
// source line 349 (1 lines)
// |        //既然没有别人共享，就没有必要复制。函数直接做两件事：|
// source line 351 (1 lines)
// |//这句把当前 PTE 的 PTE_COW 标志清掉，把 PTE_W 置 1。也就是把“COW 临时只读页”恢复成“真正可写页”。|
// source line 352 (1 lines)
// |//这句刷新这个虚拟地址对应的 TLB 项。|
// source line 353 (1 lines)
// |        //因为刚才改了 PTE 的权限，CPU 的 TLB 里可能还缓存着“这个页不可写”的旧翻译，不刷新的话 CPU 还会继续触发缺页。|
// source line 356 (1 lines)
// |    //如果 page_ref(page) != 1，说明至少还有另一条 PTE 指向同一个物理页。|
// source line 357 (1 lines)
// |    //这个时候不能直接恢复写权限，因为一旦让当前进程写这个共享页，另一个进程也会看到修改，隔离就破坏了。|
// source line 358 (1 lines)
// |//从物理页分配器里申请一个新的物理页，也就是新物理页的描述符|
// source line 359 (1 lines)
// |//如果返回 NULL，说明没有空闲物理页，函数返回 -E_NO_MEM|
// source line 363 (1 lines)
// |//page2kva(newpage) 把新物理页的描述符转换成内核虚拟地址，page2kva(page) 把旧物理页的描述符转换成内核虚拟地址。|
// source line 364 (1 lines)
// |    //memcpy(..., ..., PGSIZE) 把旧物理页的 4096 个字节完整复制到新物理页里。复制完之后，新页的内容和旧页一模一样。|
// source line 365 (1 lines)
// |//做的是“把当前进程的 addr 这个虚拟地址重新映射到 newpage 这个物理页上，权限用 perm”。这个函数内部会：|
// source line 366 (1 lines)
// |    //找到 addr 对应的 PTE；把旧 PTE 原来指向的旧物理页解除映射，旧页的 Page.ref 减一；把 PTE 改成指向 newpage，新页的 Page.ref 加一；刷新 TLB。|
// source line 367 (1 lines)
// |//如果 page_insert 失败，说明新映射没有建立成功|
// source line 369 (1 lines)
// |//把刚分配的新页释放掉，避免内存泄漏，然后返回错误|
// source line 371 (1 lines)
// |//如果成功，函数返回 0。CPU 重新执行刚才的写指令，这次当前进程的 PTE 已经指向新页，而且 perm 里包含 PTE_W，所以写成功。|
// source line 373 (9 lines)
// |/*复制前：|
// |父 PTE ──► 旧页 A，A.ref = 2|
// |子 PTE ──► 旧页 A，A.ref = 2|
// ||
// |子进程写触发缺页后：|
// |父 PTE ──► 旧页 A，A.ref = 1|
// |子 PTE ──► 新页 B，B.ref = 1|
// |父进程的 PTE 没有被改，仍然指向 A；子进程的 PTE 被 page_insert 改成 B；|
// |旧页 A 少了一条映射，所以 ref 从 2 变 1；新页 B 多了一条映射，所以 ref 从 0 变 1。*/|
// source line 403 (1 lines)
// |// Resolve only validated user pages, using the kernel's direct mapping for copying.|
// source line 472 (1 lines)
// |// vmm_init - initialize virtual memory management|
// source line 473 (1 lines)
// |//          - now just call check_vmm to check correctness of vmm|
// source line 479 (1 lines)
// |// check_vmm - check correctness of vmm|
// source line 483 (1 lines)
// |    // size_t nr_free_pages_store = nr_free_pages();|
// source line 486 (1 lines)
// |    // check_pgfault();|
// source line 494 (1 lines)
// |    // size_t nr_free_pages_store = nr_free_pages();|
// source line 580 (1 lines)
// |// check stack start & size|
// END ARCHIVE COMMENTS lab5(2).zip
// BEGIN ARCHIVE COMMENTS 本地前版 8cb8348 补回注释
// source line 79 (1 lines)
// |// find_vma - find a vma  (vma->vm_start <= addr <= vma_vm_end)|
// source line 215 (1 lines)
// |// dup_mmap - 复制 from 的 VMA 结构，并调用 copy_range 处理页表/页面|
// source line 232 (1 lines)
// |        // Challenge 1：COW 模式下共享物理页，父子都只读|
// source line 242 (1 lines)
// |// do_pgfault - 处理用户态缺页异常|
// source line 243 (1 lines)
// |// error_code 的 bit1 表示写缺页（1=写，0=读）；COW 需要区分读写。|
// END ARCHIVE COMMENTS 本地前版 8cb8348 补回注释
