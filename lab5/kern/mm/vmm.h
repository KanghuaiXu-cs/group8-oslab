#ifndef __KERN_MM_VMM_H__
#define __KERN_MM_VMM_H__

#include <defs.h>
#include <list.h>
#include <memlayout.h>
#include <sync.h>

// pre define
struct mm_struct;

// the virtual continuous memory area(vma), [vm_start, vm_end),
// addr belong to a vma means  vma.vm_start<= addr <vma.vm_end
struct vma_struct
{
    struct mm_struct *vm_mm; // the set of vma using the same PDT
    uintptr_t vm_start;      // start addr of vma
    uintptr_t vm_end;        // end addr of vma, not include the vm_end itself
    uint32_t vm_flags;       // flags of vma
    list_entry_t list_link;  // linear list link which sorted by start addr of vma
};

#define le2vma(le, member) \
    to_struct((le), struct vma_struct, member)

#define VM_READ 0x00000001
#define VM_WRITE 0x00000002
#define VM_EXEC 0x00000004
#define VM_STACK 0x00000008

// the control struct for a set of vma using the same PDT
struct mm_struct
{
    list_entry_t mmap_list;        // linear list link which sorted by start addr of vma
    struct vma_struct *mmap_cache; // current accessed vma, used for speed purpose
    pde_t *pgdir;                  // the PDT of these vma
    int map_count;                 // the count of these vma
    void *sm_priv;                 // the private data for swap manager
    int mm_count;                  // the number ofprocess which shared the mm
    lock_t mm_lock;                // mutex for using dup_mmap fun to duplicat the mm
};

struct vma_struct *find_vma(struct mm_struct *mm, uintptr_t addr);
struct vma_struct *vma_create(uintptr_t vm_start, uintptr_t vm_end, uint32_t vm_flags);
void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma);

struct mm_struct *mm_create(void);
void mm_destroy(struct mm_struct *mm);

void vmm_init(void);
int mm_map(struct mm_struct *mm, uintptr_t addr, size_t len, uint32_t vm_flags,
           struct vma_struct **vma_store);
int mm_unmap(struct mm_struct *mm, uintptr_t addr, size_t len);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr);
void exit_mmap(struct mm_struct *mm);
uintptr_t get_unmapped_area(struct mm_struct *mm, size_t len);
int mm_brk(struct mm_struct *mm, uintptr_t addr, size_t len);

extern volatile unsigned int pgfault_num;
extern struct mm_struct *check_mm_struct;

bool user_mem_check(struct mm_struct *mm, uintptr_t start, size_t len, bool write);
bool copy_from_user(struct mm_struct *mm, void *dst, const void *src, size_t len, bool writable);
bool copy_to_user(struct mm_struct *mm, void *dst, const void *src, size_t len);

static inline int
mm_count(struct mm_struct *mm)
{
    return mm->mm_count;
}

static inline void
set_mm_count(struct mm_struct *mm, int val)
{
    mm->mm_count = val;
}

static inline int
mm_count_inc(struct mm_struct *mm)
{
    mm->mm_count += 1;
    return mm->mm_count;
}

static inline int
mm_count_dec(struct mm_struct *mm)
{
    mm->mm_count -= 1;
    return mm->mm_count;
}

static inline void
lock_mm(struct mm_struct *mm)
{
    if (mm != NULL)
    {
        lock(&(mm->mm_lock));
    }
}

static inline void
unlock_mm(struct mm_struct *mm)
{
    if (mm != NULL)
    {
        unlock(&(mm->mm_lock));
    }
}

#endif /* !__KERN_MM_VMM_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 9 (1 lines)
// |// pre define|
// source line 12 (1 lines)
// |// the virtual continuous memory area(vma), [vm_start, vm_end),|
// source line 13 (1 lines)
// |// addr belong to a vma means  vma.vm_start<= addr <vma.vm_end|
// source line 16 (1 lines)
// |// the set of vma using the same PDT|
// source line 17 (1 lines)
// |// start addr of vma|
// source line 18 (1 lines)
// |// end addr of vma, not include the vm_end itself|
// source line 19 (1 lines)
// |// flags of vma|
// source line 20 (1 lines)
// |// linear list link which sorted by start addr of vma|
// source line 31 (1 lines)
// |// the control struct for a set of vma using the same PDT|
// source line 34 (1 lines)
// |// linear list link which sorted by start addr of vma|
// source line 35 (1 lines)
// |// current accessed vma, used for speed purpose|
// source line 36 (1 lines)
// |// the PDT of these vma|
// source line 37 (1 lines)
// |// the count of these vma|
// source line 38 (1 lines)
// |// the private data for swap manager|
// source line 39 (1 lines)
// |// the number ofprocess which shared the mm|
// source line 40 (1 lines)
// |// mutex for using dup_mmap fun to duplicat the mm|
// source line 111 (1 lines)
// |/* !__KERN_MM_VMM_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 9 (1 lines)
// |// pre define|
// source line 12 (1 lines)
// |// the virtual continuous memory area(vma), [vm_start, vm_end),|
// source line 13 (1 lines)
// |// addr belong to a vma means  vma.vm_start<= addr <vma.vm_end|
// source line 16 (1 lines)
// |// the set of vma using the same PDT|
// source line 17 (1 lines)
// |// start addr of vma|
// source line 18 (1 lines)
// |// end addr of vma, not include the vm_end itself|
// source line 19 (1 lines)
// |// flags of vma|
// source line 20 (1 lines)
// |// linear list link which sorted by start addr of vma|
// source line 31 (1 lines)
// |// the control struct for a set of vma using the same PDT|
// source line 34 (1 lines)
// |// linear list link which sorted by start addr of vma|
// source line 35 (1 lines)
// |// current accessed vma, used for speed purpose|
// source line 36 (1 lines)
// |// the PDT of these vma|
// source line 37 (1 lines)
// |// the count of these vma|
// source line 38 (1 lines)
// |// the private data for swap manager|
// source line 39 (1 lines)
// |// the number ofprocess which shared the mm|
// source line 40 (1 lines)
// |// mutex for using dup_mmap fun to duplicat the mm|
// source line 111 (1 lines)
// |/* !__KERN_MM_VMM_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
