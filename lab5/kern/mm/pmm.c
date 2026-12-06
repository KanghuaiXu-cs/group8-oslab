#include <proc.h>
#include <vmm.h>
#include <default_pmm.h>
#include <best_fit_pmm.h>
#include <defs.h>
#include <error.h>
#include <kmalloc.h>
#include <memlayout.h>
#include <mmu.h>
#include <pmm.h>
#include <sbi.h>
#include <dtb.h>
#include <stdio.h>
#include <string.h>
#include <sync.h>
#include <vmm.h>
#include <riscv.h>

// virtual address of physical page array
struct Page *pages;
// amount of physical memory (in pages)
size_t npage = 0;
// The kernel image is mapped at VA=KERNBASE and PA=info.base
uint_t va_pa_offset;
// memory starts at 0x80000000 in RISC-V
const size_t nbase = DRAM_BASE / PGSIZE;

// virtual address of boot-time page directory
pde_t *boot_pgdir_va = NULL;
// physical address of boot-time page directory
uintptr_t boot_pgdir_pa;

// physical memory management
const struct pmm_manager *pmm_manager;

static void check_alloc_page(void);
static void check_pgdir(void);
static void check_boot_pgdir(void);
static void page_init(void);

// init_pmm_manager - initialize a pmm_manager instance
static void init_pmm_manager(void)
{
    pmm_manager = &best_fit_pmm_manager;
    cprintf("memory management: %s\n", pmm_manager->name);
    pmm_manager->init();
}

// init_memmap - call pmm->init_memmap to build Page struct for free memory
static void init_memmap(struct Page *base, size_t n)
{
    pmm_manager->init_memmap(base, n);
}

// alloc_pages - call pmm->alloc_pages to allocate a continuous n*PAGESIZE
// memory
struct Page *alloc_pages(size_t n)
{
    struct Page *page = NULL;
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        page = pmm_manager->alloc_pages(n);
    }
    local_intr_restore(intr_flag);
    return page;
}

// free_pages - call pmm->free_pages to free a continuous n*PAGESIZE memory
void free_pages(struct Page *base, size_t n)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        pmm_manager->free_pages(base, n);
    }
    local_intr_restore(intr_flag);
}

// nr_free_pages - call pmm->nr_free_pages to get the size (nr*PAGESIZE)
// of current free memory
size_t nr_free_pages(void)
{
    size_t ret;
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        ret = pmm_manager->nr_free_pages();
    }
    local_intr_restore(intr_flag);
    return ret;
}

// lab2 物理内存初始化

/* page_init - 根据设备树信息建立物理页描述符数组，并把空闲页面交给 pmm 管理器。
 * 这是 lab2 的代码，lab5 的 pmm_init / kmalloc / alloc_pages 依赖它。 */
static void page_init(void)
{
    va_pa_offset = PHYSICAL_MEMORY_OFFSET;

    uint64_t mem_begin = get_memory_base();
    uint64_t mem_size = get_memory_size();
    if (mem_begin == 0 || mem_size == 0)
    {
        panic("page_init: DTB memory info not available");
    }

    uint64_t maxpa = mem_begin + mem_size;
    uint64_t phys_end = KERNTOP - PHYSICAL_MEMORY_OFFSET;
    if (maxpa > phys_end)
    {
        maxpa = phys_end;
    }

    cprintf("physcial memory map:\n");
    cprintf("  memory: 0x%016lx, [0x%016lx, 0x%016lx].\n",
            mem_size, mem_begin, maxpa - 1);

    npage = maxpa >> PGSHIFT;

    extern char end[];
    pages = (struct Page *)ROUNDUP((uintptr_t)end, PGSIZE);

    for (size_t i = 0; i < npage - nbase; i++)
    {
        SetPageReserved(pages + i);
    }

    uintptr_t freemem = PADDR((uintptr_t)pages + sizeof(struct Page) * (npage - nbase));
    freemem = ROUNDUP(freemem, PGSIZE);

    uint64_t free_end = ROUNDDOWN(maxpa, PGSIZE);
    if (freemem < free_end)
    {
        init_memmap(pa2page(freemem), (free_end - freemem) >> PGSHIFT);
    }
}

// boot_map_segment - setup&enable the paging mechanism
// parameters
//  la:   linear address of this memory need to map (after x86 segment map)
//  size: memory size
//  pa:   physical address of this memory
//  perm: permission of this memory
static void boot_map_segment(pde_t *pgdir, uintptr_t la, size_t size,
                             uintptr_t pa, uint32_t perm)
{
    assert(PGOFF(la) == PGOFF(pa));
    size_t n = ROUNDUP(size + PGOFF(la), PGSIZE) / PGSIZE;
    la = ROUNDDOWN(la, PGSIZE);
    pa = ROUNDDOWN(pa, PGSIZE);
    for (; n > 0; n--, la += PGSIZE, pa += PGSIZE)
    {
        pte_t *ptep = get_pte(pgdir, la, 1);
        assert(ptep != NULL);
        *ptep = pte_create(pa >> PGSHIFT, PTE_V | perm);
    }
}

// boot_alloc_page - allocate one page using pmm->alloc_pages(1)
// return value: the kernel virtual address of this allocated page
// note: this function is used to get the memory for PDT(Page Directory
// Table)&PT(Page Table)
static void *boot_alloc_page(void)
{
    struct Page *p = alloc_page();
    if (p == NULL)
    {
        panic("boot_alloc_page failed.\n");
    }
    return page2kva(p);
}

// pmm_init - setup a pmm to manage physical memory, build PDT&PT to setup
// paging mechanism
//         - check the correctness of pmm & paging mechanism, print PDT&PT
void pmm_init(void)
{
    // We need to alloc/free the physical memory (granularity is 4KB or other
    // size).
    // So a framework of physical memory manager (struct pmm_manager)is defined
    // in pmm.h
    // First we should init a physical memory manager(pmm) based on the
    // framework.
    // Then pmm can alloc/free the physical memory.
    // Now the first_fit/best_fit/worst_fit/buddy_system pmm are available.
    init_pmm_manager();

    // detect physical memory space, reserve already used memory,
    // then use pmm->init_memmap to create free page list
    page_init();

    // use pmm->check to verify the correctness of the alloc/free function in a
    // pmm
    check_alloc_page();

    // create boot_pgdir, an initial page directory(Page Directory Table, PDT)
    extern char boot_page_table_sv39[];
    boot_pgdir_va = (pte_t *)boot_page_table_sv39;
    boot_pgdir_pa = PADDR(boot_pgdir_va);

    check_pgdir();

    static_assert(KERNBASE % PTSIZE == 0 && KERNTOP % PTSIZE == 0);

    // now the basic virtual memory map(see memalyout.h) is established.
    // check the correctness of the basic virtual memory map.
    check_boot_pgdir();

    kmalloc_init();
}

// get_pte - get pte and return the kernel virtual address of this pte for la
//        - if the PT contians this pte didn't exist, alloc a page for PT
// parameter:
//  pgdir:  the kernel virtual base address of PDT
//  la:     the linear address need to map
//  create: a logical value to decide if alloc a page for PT
// return vaule: the kernel virtual address of this pte
pte_t *get_pte(pde_t *pgdir, uintptr_t la, bool create)
{
    pde_t *pdep1 = &pgdir[PDX1(la)];
    if (!(*pdep1 & PTE_V))
    {
        struct Page *page;
        if (!create || (page = alloc_page()) == NULL)
        {
            return NULL;
        }
        set_page_ref(page, 1);
        uintptr_t pa = page2pa(page);
        memset(KADDR(pa), 0, PGSIZE);
        *pdep1 = pte_create(page2ppn(page), PTE_U | PTE_V);
    }

    pde_t *pdep0 = &((pde_t *)KADDR(PDE_ADDR(*pdep1)))[PDX0(la)];
    if (!(*pdep0 & PTE_V))
    {
        struct Page *page;
        if (!create || (page = alloc_page()) == NULL)
        {
            return NULL;
        }
        set_page_ref(page, 1);
        uintptr_t pa = page2pa(page);
        memset(KADDR(pa), 0, PGSIZE);
        *pdep0 = pte_create(page2ppn(page), PTE_U | PTE_V);
    }
    return &((pte_t *)KADDR(PDE_ADDR(*pdep0)))[PTX(la)];
}

// get_page - get related Page struct for linear address la using PDT pgdir
struct Page *get_page(pde_t *pgdir, uintptr_t la, pte_t **ptep_store)
{
    pte_t *ptep = get_pte(pgdir, la, 0);
    if (ptep_store != NULL)
    {
        *ptep_store = ptep;
    }
    if (ptep != NULL && *ptep & PTE_V)
    {
        return pte2page(*ptep);
    }
    return NULL;
}

// page_remove_pte - free an Page sturct which is related linear address la
//                - and clean(invalidate) pte which is related linear address la
// note: PT is changed, so the TLB need to be invalidate
static inline void page_remove_pte(pde_t *pgdir, uintptr_t la, pte_t *ptep)
{
    if (*ptep & PTE_V)
    {
        struct Page *page = pte2page(*ptep);
        page_ref_dec(page);
        if (page_ref(page) == 0)
        {
            free_page(page);
        }
        *ptep = 0;
        tlb_invalidate(pgdir, la);
    }
}

void unmap_range(pde_t *pgdir, uintptr_t start, uintptr_t end)
{
    assert(start % PGSIZE == 0 && end % PGSIZE == 0);
    assert(USER_ACCESS(start, end));

    do
    {
        pte_t *ptep = get_pte(pgdir, start, 0);
        if (ptep == NULL)
        {
            start = ROUNDDOWN(start + PTSIZE, PTSIZE);
            continue;
        }
        if (*ptep != 0)
        {
            page_remove_pte(pgdir, start, ptep);
        }
        start += PGSIZE;
    } while (start != 0 && start < end);
}

// 撤销叶映射后逐级清理空页表。叶项全部无效时才释放该页表；
// 根表项覆盖的子目录也完全清空时，再释放子目录并清掉根表项。
void exit_range(pde_t *pgdir, uintptr_t start, uintptr_t end)
{
    assert(start % PGSIZE == 0 && end % PGSIZE == 0);
    assert(USER_ACCESS(start, end));

    for (uintptr_t base = ROUNDDOWN(start, PDSIZE); base < end; base += PDSIZE)
    {
        pde_t *root_entry = &pgdir[PDX1(base)];
        if (!(*root_entry & PTE_V))
        {
            continue;
        }
        pde_t *directory = page2kva(pde2page(*root_entry));
        bool empty_directory = 1;
        for (unsigned int i = 0; i < NPDEENTRY; ++i)
        {
            if (!(directory[i] & PTE_V))
            {
                continue;
            }
            pte_t *table = page2kva(pde2page(directory[i]));
            unsigned int j;
            for (j = 0; j < NPTEENTRY; ++j)
            {
                if (table[j] & PTE_V)
                {
                    break;
                }
            }
            if (j == NPTEENTRY)
            {
                free_page(pde2page(directory[i]));
                directory[i] = 0;
            }
            else
            {
                empty_directory = 0;
            }
        }
        if (empty_directory)
        {
            free_page(pde2page(*root_entry));
            *root_entry = 0;
        }
    }
}


//lab5 function3 2510538

/*
 * copy_range 把 from 的 [start, end) 映射复制到 to。
 * share=false 时为子进程分配新物理页、复制整页，再建立映射。
 * Lab 5 普通 fork 的 dup_mmap 传 share=true，共享已映射的物理页。
 * 原本可写的页清除 W 并置 COW；原本只读的页保留原权限标记。
 */
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share)
{
    assert(start % PGSIZE == 0 && end % PGSIZE == 0);
    assert(USER_ACCESS(start, end));

    do
    {
        // create=0 只查父页表。下级表不存在时，跳到下一个页表覆盖区间。
        pte_t *ptep = get_pte(from, start, 0);
        if (ptep == NULL)
        {
            start = ROUNDDOWN(start + PTSIZE, PTSIZE);
            continue;
        }

        if (*ptep & PTE_V)
        {
            // PTE_V 表示有效映射。保留用户权限和 COW 位，再由 PTE 找到物理页描述符。
            uint32_t perm = *ptep & (PTE_USER | PTE_COW);
            struct Page *page = pte2page(*ptep);

            if (share)
            {
                uint32_t shared_perm = perm;
                if (perm & PTE_W)
                {
                    shared_perm = (perm & ~PTE_W) | PTE_COW;
                }
                // 只有新增的子 PTE 增加 Page.ref。父 PTE 仍映射同一物理页，随后只改权限。
                // 原先只有一条映射时，父子共享后 ref 从 1 变成 2。
                if (page_insert(to, page, start, shared_perm) != 0)
                {
                    return -E_NO_MEM;
                }
                if (shared_perm != perm)
                {
                    // 子映射成功后更新父页权限，并刷新对应地址的 TLB。
                    *ptep = (*ptep & ~PTE_W) | PTE_COW;
                    tlb_invalidate(from, start);
                }
            }
            else
            {
                // 普通复制：为子进程分配新物理页，复制整页内容
                struct Page *newpage = alloc_page();
                if (newpage == NULL)
                {
                    return -E_NO_MEM;
                }
                memcpy(page2kva(newpage), page2kva(page), PGSIZE);
                // 已经复制了独立物理页，继承的 COW 标记可还原为写权限。
                if (perm & PTE_COW)
                {
                    perm = (perm & ~PTE_COW) | PTE_W;
                }
                if (page_insert(to, newpage, start, perm) != 0)
                {
                    // 新映射失败时，回收刚分配的物理页。
                    free_page(newpage);
                    return -E_NO_MEM;
                }
            }
        }
        start += PGSIZE;
    } while (start < end);

    return 0;
}


// lab4 页映射与回收基础

// page_insert - map la to the physical page with permission perm.
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm)
{
    pte_t *ptep = get_pte(pgdir, la, 1);
    if (ptep == NULL)
    {
        return -E_NO_MEM;
    }

    page_ref_inc(page);
    if (*ptep & PTE_V)
    {
        struct Page *old = pte2page(*ptep);
        if (old == page)
        {
            page_ref_dec(page);
        }
        else
        {
            page_remove_pte(pgdir, la, ptep);
        }
    }

    *ptep = pte_create(page2ppn(page), perm);
    tlb_invalidate(pgdir, la);
    return 0;
}

// page_remove - idempotent unmap: silently return when la is not mapped.
void page_remove(pde_t *pgdir, uintptr_t la)
{
    pte_t *ptep = get_pte(pgdir, la, 0);
    if (ptep != NULL)
    {
        page_remove_pte(pgdir, la, ptep);
    }
}


// invalidate a TLB entry, but only if the page tables being
// edited are the ones currently in use by the processor.
void tlb_invalidate(pde_t *pgdir, uintptr_t la)
{
    asm volatile("sfence.vma %0" : : "r"(la));
}

// pgdir_alloc_page - call alloc_page & page_insert functions to
//                  - allocate a page size memory & setup an addr map
//                  - pa<->la with linear address la and the PDT pgdir
struct Page *pgdir_alloc_page(pde_t *pgdir, uintptr_t la, uint32_t perm)
{
    struct Page *page = alloc_page();
    if (page != NULL)
    {
        if (page_insert(pgdir, page, la, perm) != 0)
        {
            free_page(page);
            return NULL;
        }
        // swap_map_swappable(check_mm_struct, la, page, 0);
        page->pra_vaddr = la;
        assert(page_ref(page) == 1);
        // cprintf("get No. %d  page: pra_vaddr %x, pra_link.prev %x,
        // pra_link_next %x in pgdir_alloc_page\n", (page-pages),
        // page->pra_vaddr,page->pra_page_link.prev,
        // page->pra_page_link.next);
    }

    return page;
}

static void check_alloc_page(void)
{
    pmm_manager->check();
    cprintf("check_alloc_page() succeeded!\n");
}

static void check_pgdir(void)
{
    // assert(npage <= KMEMSIZE / PGSIZE);
    // The memory starts at 2GB in RISC-V
    // so npage is always larger than KMEMSIZE / PGSIZE
    size_t nr_free_store;

    nr_free_store = nr_free_pages();

    assert(npage <= KERNTOP / PGSIZE);
    assert(boot_pgdir_va != NULL && (uint32_t)PGOFF(boot_pgdir_va) == 0);
    assert(get_page(boot_pgdir_va, 0x0, NULL) == NULL);

    struct Page *p1, *p2;
    p1 = alloc_page();
    assert(page_insert(boot_pgdir_va, p1, 0x0, 0) == 0);

    pte_t *ptep;
    assert((ptep = get_pte(boot_pgdir_va, 0x0, 0)) != NULL);
    assert(pte2page(*ptep) == p1);
    assert(page_ref(p1) == 1);

    ptep = (pte_t *)KADDR(PDE_ADDR(boot_pgdir_va[0]));
    ptep = (pte_t *)KADDR(PDE_ADDR(ptep[0])) + 1;
    assert(get_pte(boot_pgdir_va, PGSIZE, 0) == ptep);

    p2 = alloc_page();
    assert(page_insert(boot_pgdir_va, p2, PGSIZE, PTE_U | PTE_W) == 0);
    assert((ptep = get_pte(boot_pgdir_va, PGSIZE, 0)) != NULL);
    assert(*ptep & PTE_U);
    assert(*ptep & PTE_W);
    assert(boot_pgdir_va[0] & PTE_U);
    assert(page_ref(p2) == 1);

    assert(page_insert(boot_pgdir_va, p1, PGSIZE, 0) == 0);
    assert(page_ref(p1) == 2);
    assert(page_ref(p2) == 0);
    assert((ptep = get_pte(boot_pgdir_va, PGSIZE, 0)) != NULL);
    assert(pte2page(*ptep) == p1);
    assert((*ptep & PTE_U) == 0);

    page_remove(boot_pgdir_va, 0x0);
    assert(page_ref(p1) == 1);
    assert(page_ref(p2) == 0);

    page_remove(boot_pgdir_va, PGSIZE);
    assert(page_ref(p1) == 0);
    assert(page_ref(p2) == 0);

    assert(page_ref(pde2page(boot_pgdir_va[0])) == 1);

    pde_t *pd1 = boot_pgdir_va, *pd0 = page2kva(pde2page(boot_pgdir_va[0]));
    free_page(pde2page(pd0[0]));
    free_page(pde2page(pd1[0]));
    boot_pgdir_va[0] = 0;
    flush_tlb();

    assert(nr_free_store == nr_free_pages());

    cprintf("check_pgdir() succeeded!\n");
}

static void check_boot_pgdir(void)
{
    size_t nr_free_store;
    pte_t *ptep;
    int i;

    nr_free_store = nr_free_pages();

    for (i = ROUNDDOWN(KERNBASE, PGSIZE); i < npage * PGSIZE; i += PGSIZE)
    {
        assert((ptep = get_pte(boot_pgdir_va, (uintptr_t)KADDR(i), 0)) != NULL);
        assert(PTE_ADDR(*ptep) == i);
    }

    assert(boot_pgdir_va[0] == 0);

    struct Page *p;
    p = alloc_page();
    assert(page_insert(boot_pgdir_va, p, 0x100, PTE_W | PTE_R) == 0);
    assert(page_ref(p) == 1);
    assert(page_insert(boot_pgdir_va, p, 0x100 + PGSIZE, PTE_W | PTE_R) == 0);
    assert(page_ref(p) == 2);

    const char *str = "ucore: Hello world!!";
    strcpy((void *)0x100, str);
    assert(strcmp((void *)0x100, (void *)(0x100 + PGSIZE)) == 0);

    *(char *)(page2kva(p) + 0x100) = '\0';
    assert(strlen((const char *)0x100) == 0);

    pde_t *pd1 = boot_pgdir_va, *pd0 = page2kva(pde2page(boot_pgdir_va[0]));
    free_page(p);
    free_page(pde2page(pd0[0]));
    free_page(pde2page(pd1[0]));
    boot_pgdir_va[0] = 0;
    flush_tlb();

    assert(nr_free_store == nr_free_pages());

    cprintf("check_boot_pgdir() succeeded!\n");
}

// perm2str - use string 'u,r,w,-' to present the permission
static const char *perm2str(int perm)
{
    static char str[5];
    str[0] = (perm & PTE_U) ? 'u' : '-';
    str[1] = (perm & PTE_R) ? 'r' : '-';
    str[2] = (perm & PTE_W) ? 'w' : '-';
    str[3] = (perm & PTE_X) ? 'x' : '-';
    str[4] = '\0';
    return str;
}

// get_pgtable_items - In [left, right] range of PDT or PT, find a continuous
// linear addr space
//                  - (left_store*X_SIZE~right_store*X_SIZE) for PDT or PT
//                  - X_SIZE=PTSIZE=4M, if PDT; X_SIZE=PGSIZE=4K, if PT
// paramemters:
//  left:        no use ???
//  right:       the high side of table's range
//  start:       the low side of table's range
//  table:       the beginning addr of table
//  left_store:  the pointer of the high side of table's next range
//  right_store: the pointer of the low side of table's next range
//  return value: 0 - not a invalid item range, perm - a valid item range with
//  perm permission
static int get_pgtable_items(size_t left, size_t right, size_t start,
                             uintptr_t *table, size_t *left_store,
                             size_t *right_store)
{
    if (start >= right)
    {
        return 0;
    }
    while (start < right && !(table[start] & PTE_V))
    {
        start++;
    }
    if (start < right)
    {
        if (left_store != NULL)
        {
            *left_store = start;
        }
        int perm = (table[start++] & PTE_USER);
        while (start < right && (table[start] & PTE_USER) == perm)
        {
            start++;
        }
        if (right_store != NULL)
        {
            *right_store = start;
        }
        return perm;
    }
    return 0;
}

// lab5 function1 2510789
// 从当前进程的 Sv39 根页表出发，只输出用户可访问的虚拟地址区间。
void print_pgdir(void)
{
    if (current == NULL || current->mm == NULL)
    {
        return;
    }

    pde_t *root = current->mm->pgdir;
    cprintf("user page table (Sv39):\n");
    // 用根表项覆盖的地址范围逐段遍历，再经中间页表找到叶项。
    for (uintptr_t base = ROUNDDOWN(USERBASE, PDSIZE); base < USERTOP; base += PDSIZE)
    {
        pde_t root_entry = root[PDX1(base)];
        if (!(root_entry & PTE_V))
        {
            continue;
        }
        pde_t *directory = page2kva(pde2page(root_entry));
        for (size_t i = 0; i < NPDEENTRY; ++i)
        {
            if (!(directory[i] & PTE_V))
            {
                continue;
            }
            pte_t *table = page2kva(pde2page(directory[i]));
            size_t first, end = 0;
            int perm;
            // 合并权限相同的相邻叶项，页索引转换为左闭右开的虚拟地址区间。
            while ((perm = get_pgtable_items(0, NPTEENTRY, end, table, &first, &end)) != 0)
            {
                if (perm & PTE_U)
                {
                    uintptr_t address = base + i * PTSIZE;
                    cprintf("  [%016lx, %016lx) %s\n", address + first * PGSIZE,
                            address + end * PGSIZE, perm2str(perm));
                }
            }
        }
    }
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 17 (1 lines)
// |// virtual address of physical page array|
// source line 19 (1 lines)
// |// amount of physical memory (in pages)|
// source line 21 (1 lines)
// |// The kernel image is mapped at VA=KERNBASE and PA=info.base|
// source line 23 (1 lines)
// |// memory starts at 0x80000000 in RISC-V|
// source line 26 (1 lines)
// |// virtual address of boot-time page directory|
// source line 28 (1 lines)
// |// physical address of boot-time page directory|
// source line 31 (1 lines)
// |// physical memory management|
// source line 39 (1 lines)
// |// init_pmm_manager - initialize a pmm_manager instance|
// source line 47 (1 lines)
// |// init_memmap - call pmm->init_memmap to build Page struct for free memory|
// source line 53 (1 lines)
// |// alloc_pages - call pmm->alloc_pages to allocate a continuous n*PAGESIZE|
// source line 54 (1 lines)
// |// memory|
// source line 67 (1 lines)
// |// free_pages - call pmm->free_pages to free a continuous n*PAGESIZE memory|
// source line 78 (1 lines)
// |// nr_free_pages - call pmm->nr_free_pages to get the size (nr*PAGESIZE)|
// source line 79 (1 lines)
// |// of current free memory|
// source line 92 (1 lines)
// |//lab2 请补充你在lab2中的代码|
// source line 94 (2 lines)
// |/* page_init - 根据设备树信息建立物理页描述符数组，并把空闲页面交给 pmm 管理器。|
// | * 这是 lab2 的代码，lab5 的 pmm_init / kmalloc / alloc_pages 依赖它。 */|
// source line 138 (1 lines)
// |// boot_map_segment - setup&enable the paging mechanism|
// source line 139 (1 lines)
// |// parameters|
// source line 140 (1 lines)
// |//  la:   linear address of this memory need to map (after x86 segment map)|
// source line 141 (1 lines)
// |//  size: memory size|
// source line 142 (1 lines)
// |//  pa:   physical address of this memory|
// source line 143 (1 lines)
// |//  perm: permission of this memory|
// source line 159 (1 lines)
// |// boot_alloc_page - allocate one page using pmm->alloc_pages(1)|
// source line 160 (1 lines)
// |// return value: the kernel virtual address of this allocated page|
// source line 161 (1 lines)
// |// note: this function is used to get the memory for PDT(Page Directory|
// source line 162 (1 lines)
// |// Table)&PT(Page Table)|
// source line 173 (1 lines)
// |// pmm_init - setup a pmm to manage physical memory, build PDT&PT to setup|
// source line 174 (1 lines)
// |// paging mechanism|
// source line 175 (1 lines)
// |//         - check the correctness of pmm & paging mechanism, print PDT&PT|
// source line 178 (1 lines)
// |    // We need to alloc/free the physical memory (granularity is 4KB or other|
// source line 179 (1 lines)
// |    // size).|
// source line 180 (1 lines)
// |    // So a framework of physical memory manager (struct pmm_manager)is defined|
// source line 181 (1 lines)
// |    // in pmm.h|
// source line 182 (1 lines)
// |    // First we should init a physical memory manager(pmm) based on the|
// source line 183 (1 lines)
// |    // framework.|
// source line 184 (1 lines)
// |    // Then pmm can alloc/free the physical memory.|
// source line 185 (1 lines)
// |    // Now the first_fit/best_fit/worst_fit/buddy_system pmm are available.|
// source line 188 (1 lines)
// |    // detect physical memory space, reserve already used memory,|
// source line 189 (1 lines)
// |    // then use pmm->init_memmap to create free page list|
// source line 192 (1 lines)
// |    // use pmm->check to verify the correctness of the alloc/free function in a|
// source line 193 (1 lines)
// |    // pmm|
// source line 196 (1 lines)
// |    // create boot_pgdir, an initial page directory(Page Directory Table, PDT)|
// source line 205 (1 lines)
// |    // now the basic virtual memory map(see memalyout.h) is established.|
// source line 206 (1 lines)
// |    // check the correctness of the basic virtual memory map.|
// source line 212 (1 lines)
// |// get_pte - get pte and return the kernel virtual address of this pte for la|
// source line 213 (1 lines)
// |//        - if the PT contians this pte didn't exist, alloc a page for PT|
// source line 214 (1 lines)
// |// parameter:|
// source line 215 (1 lines)
// |//  pgdir:  the kernel virtual base address of PDT|
// source line 216 (1 lines)
// |//  la:     the linear address need to map|
// source line 217 (1 lines)
// |//  create: a logical value to decide if alloc a page for PT|
// source line 218 (1 lines)
// |// return vaule: the kernel virtual address of this pte|
// source line 251 (1 lines)
// |// get_page - get related Page struct for linear address la using PDT pgdir|
// source line 266 (1 lines)
// |// page_remove_pte - free an Page sturct which is related linear address la|
// source line 267 (1 lines)
// |//                - and clean(invalidate) pte which is related linear address la|
// source line 268 (1 lines)
// |// note: PT is changed, so the TLB need to be invalidate|
// source line 317 (1 lines)
// |        // level 1 page directory entry|
// source line 319 (1 lines)
// |        // if there is a valid entry, get into level 0|
// source line 320 (1 lines)
// |        // and try to free all page tables pointed to by|
// source line 321 (1 lines)
// |        // all valid entries in level 0 page directory,|
// source line 322 (1 lines)
// |        // then try to free this level 0 page directory|
// source line 323 (1 lines)
// |        // and update level 1 entry|
// source line 327 (1 lines)
// |            // try to free all page tables|
// source line 335 (1 lines)
// |                    // try to free page table|
// source line 343 (1 lines)
// |                    // free it only when all entry are already invalid|
// source line 354 (1 lines)
// |            // free level 0 page directory only when all pde0s in it are already invalid|
// source line 367 (1 lines)
// |//lab5 function3 YOUR CODE |
// source line 369 (4 lines)
// |/* copy_range - 把 from 地址空间中 [start,end) 的映射复制到 to 地址空间。|
// | * share=false：为子进程分配新物理页，并把父页内容复制过去（普通 fork）。|
// | * share=true ：COW 模式，让父子进程共享同一个物理页，只读映射；|
// | *              写保护由 do_pgfault 在写缺页时再复制。 */|
// source line 394 (1 lines)
// |                // COW：父页和子页都去掉写权限，引用计数在 page_insert 中增加|
// source line 407 (1 lines)
// |                // 普通复制：为子进程分配新物理页，复制整页内容|
// source line 428 (1 lines)
// |//lab4 请补充你在lab4中的代码|
// source line 430 (1 lines)
// |// page_insert - map la to the physical page with permission perm.|
// source line 458 (1 lines)
// |// page_remove - idempotent unmap: silently return when la is not mapped.|
// source line 469 (1 lines)
// |// invalidate a TLB entry, but only if the page tables being|
// source line 470 (1 lines)
// |// edited are the ones currently in use by the processor.|
// source line 476 (1 lines)
// |// pgdir_alloc_page - call alloc_page & page_insert functions to|
// source line 477 (1 lines)
// |//                  - allocate a page size memory & setup an addr map|
// source line 478 (1 lines)
// |//                  - pa<->la with linear address la and the PDT pgdir|
// source line 489 (1 lines)
// |        // swap_map_swappable(check_mm_struct, la, page, 0);|
// source line 492 (1 lines)
// |        // cprintf("get No. %d  page: pra_vaddr %x, pra_link.prev %x,|
// source line 493 (1 lines)
// |        // pra_link_next %x in pgdir_alloc_page\n", (page-pages),|
// source line 494 (1 lines)
// |        // page->pra_vaddr,page->pra_page_link.prev,|
// source line 495 (1 lines)
// |        // page->pra_page_link.next);|
// source line 509 (1 lines)
// |    // assert(npage <= KMEMSIZE / PGSIZE);|
// source line 510 (1 lines)
// |    // The memory starts at 2GB in RISC-V|
// source line 511 (1 lines)
// |    // so npage is always larger than KMEMSIZE / PGSIZE|
// source line 611 (1 lines)
// |// perm2str - use string 'u,r,w,-' to present the permission|
// source line 622 (1 lines)
// |// get_pgtable_items - In [left, right] range of PDT or PT, find a continuous|
// source line 623 (1 lines)
// |// linear addr space|
// source line 624 (1 lines)
// |//                  - (left_store*X_SIZE~right_store*X_SIZE) for PDT or PT|
// source line 625 (1 lines)
// |//                  - X_SIZE=PTSIZE=4M, if PDT; X_SIZE=PGSIZE=4K, if PT|
// source line 626 (1 lines)
// |// paramemters:|
// source line 627 (1 lines)
// |//  left:        no use ???|
// source line 628 (1 lines)
// |//  right:       the high side of table's range|
// source line 629 (1 lines)
// |//  start:       the low side of table's range|
// source line 630 (1 lines)
// |//  table:       the beginning addr of table|
// source line 631 (1 lines)
// |//  left_store:  the pointer of the high side of table's next range|
// source line 632 (1 lines)
// |//  right_store: the pointer of the low side of table's next range|
// source line 633 (1 lines)
// |//  return value: 0 - not a invalid item range, perm - a valid item range with|
// source line 634 (1 lines)
// |//  perm permission|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 19 (1 lines)
// |// virtual address of physical page array|
// source line 21 (1 lines)
// |// amount of physical memory (in pages)|
// source line 23 (1 lines)
// |// The kernel image is mapped at VA=KERNBASE and PA=info.base|
// source line 25 (1 lines)
// |// memory starts at 0x80000000 in RISC-V|
// source line 28 (1 lines)
// |// virtual address of boot-time page directory|
// source line 30 (1 lines)
// |// physical address of boot-time page directory|
// source line 33 (1 lines)
// |// physical memory management|
// source line 41 (1 lines)
// |// init_pmm_manager - initialize a pmm_manager instance|
// source line 49 (1 lines)
// |// init_memmap - call pmm->init_memmap to build Page struct for free memory|
// source line 55 (1 lines)
// |// alloc_pages - call pmm->alloc_pages to allocate a continuous n*PAGESIZE|
// source line 56 (1 lines)
// |// memory|
// source line 69 (1 lines)
// |// free_pages - call pmm->free_pages to free a continuous n*PAGESIZE memory|
// source line 80 (1 lines)
// |// nr_free_pages - call pmm->nr_free_pages to get the size (nr*PAGESIZE)|
// source line 81 (1 lines)
// |// of current free memory|
// source line 94 (1 lines)
// |// lab2 物理内存初始化|
// source line 96 (2 lines)
// |/* page_init - 根据设备树信息建立物理页描述符数组，并把空闲页面交给 pmm 管理器。|
// | * 这是 lab2 的代码，lab5 的 pmm_init / kmalloc / alloc_pages 依赖它。 */|
// source line 140 (1 lines)
// |// boot_map_segment - setup&enable the paging mechanism|
// source line 141 (1 lines)
// |// parameters|
// source line 142 (1 lines)
// |//  la:   linear address of this memory need to map (after x86 segment map)|
// source line 143 (1 lines)
// |//  size: memory size|
// source line 144 (1 lines)
// |//  pa:   physical address of this memory|
// source line 145 (1 lines)
// |//  perm: permission of this memory|
// source line 161 (1 lines)
// |// boot_alloc_page - allocate one page using pmm->alloc_pages(1)|
// source line 162 (1 lines)
// |// return value: the kernel virtual address of this allocated page|
// source line 163 (1 lines)
// |// note: this function is used to get the memory for PDT(Page Directory|
// source line 164 (1 lines)
// |// Table)&PT(Page Table)|
// source line 175 (1 lines)
// |// pmm_init - setup a pmm to manage physical memory, build PDT&PT to setup|
// source line 176 (1 lines)
// |// paging mechanism|
// source line 177 (1 lines)
// |//         - check the correctness of pmm & paging mechanism, print PDT&PT|
// source line 180 (1 lines)
// |    // We need to alloc/free the physical memory (granularity is 4KB or other|
// source line 181 (1 lines)
// |    // size).|
// source line 182 (1 lines)
// |    // So a framework of physical memory manager (struct pmm_manager)is defined|
// source line 183 (1 lines)
// |    // in pmm.h|
// source line 184 (1 lines)
// |    // First we should init a physical memory manager(pmm) based on the|
// source line 185 (1 lines)
// |    // framework.|
// source line 186 (1 lines)
// |    // Then pmm can alloc/free the physical memory.|
// source line 187 (1 lines)
// |    // Now the first_fit/best_fit/worst_fit/buddy_system pmm are available.|
// source line 190 (1 lines)
// |    // detect physical memory space, reserve already used memory,|
// source line 191 (1 lines)
// |    // then use pmm->init_memmap to create free page list|
// source line 194 (1 lines)
// |    // use pmm->check to verify the correctness of the alloc/free function in a|
// source line 195 (1 lines)
// |    // pmm|
// source line 198 (1 lines)
// |    // create boot_pgdir, an initial page directory(Page Directory Table, PDT)|
// source line 207 (1 lines)
// |    // now the basic virtual memory map(see memalyout.h) is established.|
// source line 208 (1 lines)
// |    // check the correctness of the basic virtual memory map.|
// source line 214 (1 lines)
// |// get_pte - get pte and return the kernel virtual address of this pte for la|
// source line 215 (1 lines)
// |//        - if the PT contians this pte didn't exist, alloc a page for PT|
// source line 216 (1 lines)
// |// parameter:|
// source line 217 (1 lines)
// |//  pgdir:  the kernel virtual base address of PDT|
// source line 218 (1 lines)
// |//  la:     the linear address need to map|
// source line 219 (1 lines)
// |//  create: a logical value to decide if alloc a page for PT|
// source line 220 (1 lines)
// |// return vaule: the kernel virtual address of this pte|
// source line 253 (1 lines)
// |// get_page - get related Page struct for linear address la using PDT pgdir|
// source line 268 (1 lines)
// |// page_remove_pte - free an Page sturct which is related linear address la|
// source line 269 (1 lines)
// |//                - and clean(invalidate) pte which is related linear address la|
// source line 270 (1 lines)
// |// note: PT is changed, so the TLB need to be invalidate|
// source line 355 (1 lines)
// |//lab5 function3 2510538|
// source line 357 (4 lines)
// |/* copy_range - 把 from 地址空间中 [start,end) 的映射复制到 to 地址空间。|
// | * share=false：为子进程分配新物理页，并把父页内容复制过去（普通 fork）。|
// | * share=true ：COW 模式，让父子进程共享同一个物理页，只读映射；|
// | *              写保护由 do_pgfault 在写缺页时再复制。 */|
// source line 362 (1 lines)
// |//具体内容：1get_pte查父页表，父页表不存在就跳过；2获取perm和Page；3COW共享，清理PTE_W，打开PTE_COW，page_insert，更新父PTE；4普通复制，alloc_page，memcpy，page_insert|
// source line 370 (1 lines)
// |//ptep = get_pte(from, start, 0)：查父页表；create=0 表示不新建页表页；|
// source line 377 (1 lines)
// |//PTE_V：1表示有效，0表示无效。valid，合法位|
// source line 379 (1 lines)
// |//取权限和 COW 标志；|
// source line 380 (1 lines)
// |//PTE 转成物理页描述符|
// source line 384 (1 lines)
// |//共享时的权限；|
// source line 385 (1 lines)
// |//写权限；|
// source line 389 (1 lines)
// |//在子页表建立映射；|
// source line 399 (1 lines)
// |            //page_insert(to, ...) 是给子进程新增一条 PTE，所以旧物理页的 Page.ref 加一；|
// source line 400 (1 lines)
// |            // 父进程这边的 *ptep = ... 只是把同一条父 PTE 从可写改成只读并打上 PTE_COW，并没有新增映射，所以父进程这边的 Page.ref 不变。fork 后总引用数从 1 变成 2，正好等于父子两条 PTE。|
// source line 403 (1 lines)
// |                // 普通复制：为子进程分配新物理页，复制整页内容|
// source line 409 (1 lines)
// |//整页复制；|
// source line 416 (1 lines)
// |//失败时释放|
// source line 417 (1 lines)
// |//内存不足|
// source line 428 (1 lines)
// |// lab4 页映射与回收基础|
// source line 430 (1 lines)
// |// page_insert - map la to the physical page with permission perm.|
// source line 458 (1 lines)
// |// page_remove - idempotent unmap: silently return when la is not mapped.|
// source line 469 (1 lines)
// |// invalidate a TLB entry, but only if the page tables being|
// source line 470 (1 lines)
// |// edited are the ones currently in use by the processor.|
// source line 476 (1 lines)
// |// pgdir_alloc_page - call alloc_page & page_insert functions to|
// source line 477 (1 lines)
// |//                  - allocate a page size memory & setup an addr map|
// source line 478 (1 lines)
// |//                  - pa<->la with linear address la and the PDT pgdir|
// source line 489 (1 lines)
// |        // swap_map_swappable(check_mm_struct, la, page, 0);|
// source line 492 (1 lines)
// |        // cprintf("get No. %d  page: pra_vaddr %x, pra_link.prev %x,|
// source line 493 (1 lines)
// |        // pra_link_next %x in pgdir_alloc_page\n", (page-pages),|
// source line 494 (1 lines)
// |        // page->pra_vaddr,page->pra_page_link.prev,|
// source line 495 (1 lines)
// |        // page->pra_page_link.next);|
// source line 509 (1 lines)
// |    // assert(npage <= KMEMSIZE / PGSIZE);|
// source line 510 (1 lines)
// |    // The memory starts at 2GB in RISC-V|
// source line 511 (1 lines)
// |    // so npage is always larger than KMEMSIZE / PGSIZE|
// source line 611 (1 lines)
// |// perm2str - use string 'u,r,w,-' to present the permission|
// source line 623 (1 lines)
// |// get_pgtable_items - In [left, right] range of PDT or PT, find a continuous|
// source line 624 (1 lines)
// |// linear addr space|
// source line 625 (1 lines)
// |//                  - (left_store*X_SIZE~right_store*X_SIZE) for PDT or PT|
// source line 626 (1 lines)
// |//                  - X_SIZE=PTSIZE=4M, if PDT; X_SIZE=PGSIZE=4K, if PT|
// source line 627 (1 lines)
// |// paramemters:|
// source line 628 (1 lines)
// |//  left:        no use ???|
// source line 629 (1 lines)
// |//  right:       the high side of table's range|
// source line 630 (1 lines)
// |//  start:       the low side of table's range|
// source line 631 (1 lines)
// |//  table:       the beginning addr of table|
// source line 632 (1 lines)
// |//  left_store:  the pointer of the high side of table's next range|
// source line 633 (1 lines)
// |//  right_store: the pointer of the low side of table's next range|
// source line 634 (1 lines)
// |//  return value: 0 - not a invalid item range, perm - a valid item range with|
// source line 635 (1 lines)
// |//  perm permission|
// source line 668 (1 lines)
// |// lab5 function1 2510789. Report only mappings accessible by this user process.|
// END ARCHIVE COMMENTS lab5(2).zip
// BEGIN ARCHIVE COMMENTS 本地前版 8cb8348 补回注释
// source line 357 (4 lines)
// |/* copy_range - 把 from 地址空间中 [start,end) 的映射复制到 to 地址空间。|
// | * share=false：为子进程分配新物理页，并把父页内容复制过去（普通 fork）。|
// | * share=true ：COW 模式，让父子进程共享同一个物理页，只读映射；|
// | *              写保护由 do_pgfault 在写缺页时再复制。 */|
// END ARCHIVE COMMENTS 本地前版 8cb8348 补回注释
