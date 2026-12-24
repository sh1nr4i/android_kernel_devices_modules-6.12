// SPDX-License-Identifier: GPL-2.0
/*
 * Minimal Linux 6.12 C implementation of Android /dev/ashmem compatibility
 * driver for Infinity-X (Android 14 vendor / Android 16 system) on GKI 6.12
 * kernels built without CONFIG_RUST / CONFIG_ASHMEM.
 */

#include <linux/compat.h>
#include <linux/falloc.h>
#include <linux/file.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/ioctl.h>
#include <linux/list.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/mman.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/seq_file.h>
#include <linux/shmem_fs.h>
#include <linux/slab.h>
#include <linux/types.h>
#include <linux/uaccess.h>
#include <linux/uio.h>

#define ASHMEM_NAME_LEN		256
#define ASHMEM_NAME_DEF		"dev/ashmem"
#define ASHMEM_NAME_PREFIX	"dev/ashmem/"
#define ASHMEM_NAME_PREFIX_LEN	(sizeof(ASHMEM_NAME_PREFIX) - 1)
#define ASHMEM_FULL_NAME_LEN	(ASHMEM_NAME_LEN + ASHMEM_NAME_PREFIX_LEN)

#define ASHMEM_NOT_PURGED	0
#define ASHMEM_WAS_PURGED	1
#define ASHMEM_IS_UNPINNED	0
#define ASHMEM_IS_PINNED	1
#define ASHMEM_PROT_MASK	(PROT_EXEC | PROT_READ | PROT_WRITE)

struct ashmem_pin {
	__u32 offset;
	__u32 len;
};

#define __ASHMEMIOC		0x77

enum {
	ASHMEM_SET_NAME		= _IOW(__ASHMEMIOC, 1, char[ASHMEM_NAME_LEN]),
	ASHMEM_GET_NAME		= _IOR(__ASHMEMIOC, 2, char[ASHMEM_NAME_LEN]),
	ASHMEM_SET_SIZE		= _IOW(__ASHMEMIOC, 3, size_t),
	ASHMEM_GET_SIZE		= _IO(__ASHMEMIOC, 4),
	ASHMEM_SET_PROT_MASK	= _IOW(__ASHMEMIOC, 5, unsigned long),
	ASHMEM_GET_PROT_MASK	= _IO(__ASHMEMIOC, 6),
	ASHMEM_PIN		= _IOW(__ASHMEMIOC, 7, struct ashmem_pin),
	ASHMEM_UNPIN		= _IOW(__ASHMEMIOC, 8, struct ashmem_pin),
	ASHMEM_GET_PIN_STATUS	= _IO(__ASHMEMIOC, 9),
	ASHMEM_PURGE_ALL_CACHES	= _IO(__ASHMEMIOC, 10),
	ASHMEM_GET_FILE_ID	= _IOR(__ASHMEMIOC, 11, unsigned long),
};

#ifdef CONFIG_COMPAT
enum {
	COMPAT_ASHMEM_SET_SIZE		= _IOW(__ASHMEMIOC, 3, compat_size_t),
	COMPAT_ASHMEM_SET_PROT_MASK	= _IOW(__ASHMEMIOC, 5, unsigned int),
	COMPAT_ASHMEM_GET_FILE_ID	= _IOR(__ASHMEMIOC, 11, compat_uptr_t),
};
#endif

struct ashmem_area {
	char name[ASHMEM_FULL_NAME_LEN];
	struct list_head unpinned_list;
	struct file *file;
	size_t size;
	unsigned long prot_mask;
};

struct ashmem_range {
	struct list_head lru;
	struct list_head unpinned;
	struct ashmem_area *asma;
	size_t pgstart;
	size_t pgend;
	unsigned int purged;
};

static DEFINE_MUTEX(ashmem_mutex);
static LIST_HEAD(ashmem_lru_list);
static atomic_long_t ashmem_lru_count = ATOMIC_LONG_INIT(0);
static struct shrinker *ashmem_shrinker;

static inline size_t range_size(const struct ashmem_range *range)
{
	return range->pgend - range->pgstart + 1;
}

static inline bool range_on_lru(const struct ashmem_range *range)
{
	return range->purged == ASHMEM_NOT_PURGED;
}

static void lru_add(struct ashmem_range *range)
{
	list_add_tail(&range->lru, &ashmem_lru_list);
	atomic_long_add(range_size(range), &ashmem_lru_count);
}

static void lru_del(struct ashmem_range *range)
{
	list_del(&range->lru);
	atomic_long_sub(range_size(range), &ashmem_lru_count);
}

static void range_del(struct ashmem_range *range)
{
	list_del(&range->unpinned);
	if (range_on_lru(range))
		lru_del(range);
	kfree(range);
}

static int range_alloc(struct ashmem_area *asma, struct ashmem_range *prev_range,
		       unsigned int purged, size_t start, size_t end,
		       struct ashmem_range **new_range)
{
	struct ashmem_range *range = *new_range;

	*new_range = NULL;
	if (!range) {
		range = kzalloc(sizeof(*range), GFP_KERNEL);
		if (!range)
			return -ENOMEM;
	}
	range->asma = asma;
	range->pgstart = start;
	range->pgend = end;
	range->purged = purged;
	list_add(&range->unpinned, &prev_range->unpinned);
	if (range_on_lru(range))
		lru_add(range);
	return 0;
}

static void range_shrink(struct ashmem_range *range, size_t start, size_t end)
{
	size_t pre = range_size(range);

	range->pgstart = start;
	range->pgend = end;
	if (range_on_lru(range))
		atomic_long_sub(pre - range_size(range), &ashmem_lru_count);
}

static int ashmem_open(struct inode *inode, struct file *file)
{
	struct ashmem_area *asma;

	asma = kzalloc(sizeof(*asma), GFP_KERNEL);
	if (!asma)
		return -ENOMEM;

	INIT_LIST_HEAD(&asma->unpinned_list);
	memcpy(asma->name, ASHMEM_NAME_PREFIX, ASHMEM_NAME_PREFIX_LEN);
	asma->prot_mask = ASHMEM_PROT_MASK;
	file->private_data = asma;
	return 0;
}

static int ashmem_release(struct inode *ignored, struct file *file)
{
	struct ashmem_area *asma = file->private_data;
	struct ashmem_range *range, *next;

	mutex_lock(&ashmem_mutex);
	list_for_each_entry_safe(range, next, &asma->unpinned_list, unpinned)
		range_del(range);
	mutex_unlock(&ashmem_mutex);

	if (asma->file)
		fput(asma->file);
	kfree(asma);
	return 0;
}

static ssize_t ashmem_read_iter(struct kiocb *iocb, struct iov_iter *iter)
{
	struct ashmem_area *asma = iocb->ki_filp->private_data;
	struct file *vmfile;
	ssize_t ret;

	mutex_lock(&ashmem_mutex);
	if (!asma->file) {
		mutex_unlock(&ashmem_mutex);
		return 0;
	}
	vmfile = get_file(asma->file);
	mutex_unlock(&ashmem_mutex);

	ret = vfs_iter_read(vmfile, iter, &iocb->ki_pos, 0);
	fput(vmfile);
	return ret;
}

static loff_t ashmem_llseek(struct file *file, loff_t offset, int origin)
{
	struct ashmem_area *asma = file->private_data;
	loff_t ret;

	mutex_lock(&ashmem_mutex);
	if (asma->size == 0 || !asma->file) {
		mutex_unlock(&ashmem_mutex);
		return -EINVAL;
	}
	ret = vfs_llseek(asma->file, offset, origin);
	if (ret >= 0)
		file->f_pos = asma->file->f_pos;
	mutex_unlock(&ashmem_mutex);
	return ret;
}

static inline unsigned long calc_vm_may_flags(unsigned long prot)
{
	unsigned long flags = 0;

	if (prot & PROT_READ)
		flags |= VM_MAYREAD;
	if (prot & PROT_WRITE)
		flags |= VM_MAYWRITE;
	if (prot & PROT_EXEC)
		flags |= VM_MAYEXEC;
	return flags;
}

static int ashmem_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct ashmem_area *asma = file->private_data;
	int ret = 0;

	mutex_lock(&ashmem_mutex);
	if (!asma->size) {
		ret = -EINVAL;
		goto out;
	}
	if (vma->vm_flags & ~calc_vm_prot_bits(asma->prot_mask, 0) &
	    (VM_READ | VM_WRITE | VM_EXEC)) {
		ret = -EPERM;
		goto out;
	}
	vm_flags_clear(vma, ~calc_vm_may_flags(asma->prot_mask) &
		       (VM_MAYREAD | VM_MAYWRITE | VM_MAYEXEC));

	if (!asma->file) {
		char *name = ASHMEM_NAME_DEF;
		struct file *vmfile;

		if (asma->name[ASHMEM_NAME_PREFIX_LEN] != '\0')
			name = asma->name;

		vmfile = shmem_file_setup(name, asma->size, vma->vm_flags);
		if (IS_ERR(vmfile)) {
			ret = PTR_ERR(vmfile);
			goto out;
		}
		vmfile->f_mode |= FMODE_LSEEK;
		asma->file = vmfile;
	}

	vma_set_file(vma, asma->file);
	ret = asma->file->f_op->mmap(asma->file, vma);
out:
	mutex_unlock(&ashmem_mutex);
	return ret;
}

static int ashmem_pin(struct ashmem_area *asma, size_t pgstart, size_t pgend,
		      struct ashmem_range **new_range)
{
	struct ashmem_range *range, *next;
	int ret = ASHMEM_NOT_PURGED;

	list_for_each_entry_safe(range, next, &asma->unpinned_list, unpinned) {
		if (range->pgstart > pgend)
			break;
		if (range->pgend >= pgstart) {
			if (range->purged == ASHMEM_WAS_PURGED)
				ret = ASHMEM_WAS_PURGED;

			if (pgstart <= range->pgstart && pgend >= range->pgend) {
				range_del(range);
			} else if (range->pgstart >= pgstart) {
				range_shrink(range, pgend + 1, range->pgend);
			} else if (range->pgend <= pgend) {
				range_shrink(range, range->pgstart, pgstart - 1);
			} else {
				size_t orig_end = range->pgend;

				range_shrink(range, range->pgstart, pgstart - 1);
				if (range_alloc(asma, range, range->purged,
						pgend + 1, orig_end, new_range))
					return -ENOMEM;
				break;
			}
		}
	}
	return ret;
}

static int ashmem_unpin(struct ashmem_area *asma, size_t pgstart, size_t pgend,
			struct ashmem_range **new_range)
{
	struct ashmem_range *range, *next;
	unsigned int purged = ASHMEM_NOT_PURGED;
	struct ashmem_range *insert_after = list_entry(&asma->unpinned_list,
						       struct ashmem_range, unpinned);

	list_for_each_entry_safe(range, next, &asma->unpinned_list, unpinned) {
		if (range->pgstart > pgend)
			break;
		if (range->pgend >= pgstart) {
			if (range->pgstart <= pgstart && range->pgend >= pgend)
				return 0;
			if (range->pgstart < pgstart)
				pgstart = range->pgstart;
			if (range->pgend > pgend)
				pgend = range->pgend;
			purged |= range->purged;
			range_del(range);
		} else {
			insert_after = range;
		}
	}

	return range_alloc(asma, insert_after, purged, pgstart, pgend, new_range);
}

static int ashmem_get_pin_status(struct ashmem_area *asma, size_t pgstart,
				 size_t pgend)
{
	struct ashmem_range *range;

	list_for_each_entry(range, &asma->unpinned_list, unpinned) {
		if (range->pgstart > pgend)
			break;
		if (range->pgend >= pgstart)
			return ASHMEM_IS_UNPINNED;
	}
	return ASHMEM_IS_PINNED;
}

static int ashmem_pin_unpin(struct ashmem_area *asma, unsigned int cmd,
			    void __user *p)
{
	struct ashmem_pin pin;
	size_t pgstart, pgend, max_size;
	struct ashmem_range *new_range = NULL;
	int ret;

	if (copy_from_user(&pin, p, sizeof(pin)))
		return -EFAULT;

	if (cmd != ASHMEM_GET_PIN_STATUS) {
		new_range = kzalloc(sizeof(*new_range), GFP_KERNEL);
		if (!new_range)
			return -ENOMEM;
	}

	mutex_lock(&ashmem_mutex);
	if (!asma->file) {
		ret = -EINVAL;
		goto out;
	}

	max_size = PAGE_ALIGN(asma->size);
	if (pin.offset > max_size) {
		ret = -EINVAL;
		goto out;
	}
	if (!pin.len)
		pin.len = max_size - pin.offset;
	if ((pin.offset | pin.len) & ~PAGE_MASK) {
		ret = -EINVAL;
		goto out;
	}
	if (pin.len > max_size - pin.offset) {
		ret = -EINVAL;
		goto out;
	}
	if (!pin.len) {
		ret = (cmd == ASHMEM_UNPIN) ? 0 :
		      (cmd == ASHMEM_PIN) ? ASHMEM_NOT_PURGED : ASHMEM_IS_PINNED;
		goto out;
	}

	pgstart = pin.offset / PAGE_SIZE;
	pgend = pgstart + (pin.len / PAGE_SIZE) - 1;

	switch (cmd) {
	case ASHMEM_PIN:
		ret = ashmem_pin(asma, pgstart, pgend, &new_range);
		break;
	case ASHMEM_UNPIN:
		ret = ashmem_unpin(asma, pgstart, pgend, &new_range);
		break;
	case ASHMEM_GET_PIN_STATUS:
		ret = ashmem_get_pin_status(asma, pgstart, pgend);
		break;
	default:
		ret = -EINVAL;
		break;
	}
out:
	mutex_unlock(&ashmem_mutex);
	kfree(new_range);
	return ret;
}

static unsigned long ashmem_shrink_count(struct shrinker *s,
					 struct shrink_control *sc)
{
	long cnt = atomic_long_read(&ashmem_lru_count);

	return cnt > 0 ? (unsigned long)cnt : 0;
}

static unsigned long ashmem_shrink_scan(struct shrinker *s,
					struct shrink_control *sc)
{
	struct ashmem_range *range, *next;
	unsigned long freed = 0;

	if (!mutex_trylock(&ashmem_mutex))
		return SHRINK_STOP;

	list_for_each_entry_safe(range, next, &ashmem_lru_list, lru) {
		loff_t start = (loff_t)range->pgstart * PAGE_SIZE;
		loff_t len = (loff_t)range_size(range) * PAGE_SIZE;
		struct file *vmfile = range->asma->file;

		if (vmfile) {
			range->purged = ASHMEM_WAS_PURGED;
			lru_del(range);
			vfs_fallocate(vmfile,
				      FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE,
				      start, len);
			freed += range_size(range);
		}
		if (sc && freed >= sc->nr_to_scan)
			break;
	}
	mutex_unlock(&ashmem_mutex);
	return freed ? freed : SHRINK_STOP;
}

static long ashmem_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct ashmem_area *asma = file->private_data;
	long ret = -ENOTTY;

	switch (cmd) {
	case ASHMEM_SET_NAME: {
		char local_name[ASHMEM_NAME_LEN];

		if (copy_from_user(local_name, (void __user *)arg, ASHMEM_NAME_LEN))
			return -EFAULT;
		local_name[ASHMEM_NAME_LEN - 1] = '\0';
		mutex_lock(&ashmem_mutex);
		if (asma->file) {
			ret = -EINVAL;
		} else {
			strscpy(asma->name + ASHMEM_NAME_PREFIX_LEN, local_name,
				ASHMEM_NAME_LEN);
			ret = 0;
		}
		mutex_unlock(&ashmem_mutex);
		break;
	}
	case ASHMEM_GET_NAME: {
		char local_name[ASHMEM_NAME_LEN];

		mutex_lock(&ashmem_mutex);
		if (asma->name[ASHMEM_NAME_PREFIX_LEN] != '\0')
			strscpy(local_name, asma->name + ASHMEM_NAME_PREFIX_LEN,
				ASHMEM_NAME_LEN);
		else
			strscpy(local_name, ASHMEM_NAME_DEF, ASHMEM_NAME_LEN);
		mutex_unlock(&ashmem_mutex);
		if (copy_to_user((void __user *)arg, local_name,
				 strlen(local_name) + 1))
			return -EFAULT;
		ret = 0;
		break;
	}
	case ASHMEM_SET_SIZE:
		mutex_lock(&ashmem_mutex);
		if (asma->file)
			ret = -EINVAL;
		else {
			asma->size = (size_t)arg;
			ret = 0;
		}
		mutex_unlock(&ashmem_mutex);
		break;
	case ASHMEM_GET_SIZE:
		ret = (long)READ_ONCE(asma->size);
		break;
	case ASHMEM_SET_PROT_MASK:
		mutex_lock(&ashmem_mutex);
		if ((asma->prot_mask & arg) != arg) {
			ret = -EINVAL;
		} else {
			asma->prot_mask = arg;
			ret = 0;
		}
		mutex_unlock(&ashmem_mutex);
		break;
	case ASHMEM_GET_PROT_MASK:
		ret = (long)READ_ONCE(asma->prot_mask);
		break;
	case ASHMEM_PIN:
	case ASHMEM_UNPIN:
	case ASHMEM_GET_PIN_STATUS:
		ret = ashmem_pin_unpin(asma, cmd, (void __user *)arg);
		break;
	case ASHMEM_PURGE_ALL_CACHES: {
		struct shrink_control sc = {
			.gfp_mask = GFP_KERNEL,
			.nr_to_scan = LONG_MAX,
		};
		if (!capable(CAP_SYS_ADMIN))
			return -EPERM;
		ret = (long)ashmem_shrink_scan(NULL, &sc);
		if (ret == (long)SHRINK_STOP)
			ret = 0;
		break;
	}
	case ASHMEM_GET_FILE_ID: {
		unsigned long ino;

		mutex_lock(&ashmem_mutex);
		if (!asma->file) {
			mutex_unlock(&ashmem_mutex);
			return -EINVAL;
		}
		ino = file_inode(asma->file)->i_ino;
		mutex_unlock(&ashmem_mutex);
		if (copy_to_user((void __user *)arg, &ino, sizeof(ino)))
			return -EFAULT;
		ret = 0;
		break;
	}
	}
	return ret;
}

#ifdef CONFIG_COMPAT
static long ashmem_compat_ioctl(struct file *file, unsigned int cmd,
				unsigned long arg)
{
	switch (cmd) {
	case COMPAT_ASHMEM_SET_SIZE:
		cmd = ASHMEM_SET_SIZE;
		break;
	case COMPAT_ASHMEM_SET_PROT_MASK:
		cmd = ASHMEM_SET_PROT_MASK;
		break;
	case COMPAT_ASHMEM_GET_FILE_ID: {
		struct ashmem_area *asma = file->private_data;
		compat_uptr_t ino;

		mutex_lock(&ashmem_mutex);
		if (!asma->file) {
			mutex_unlock(&ashmem_mutex);
			return -EINVAL;
		}
		ino = (compat_uptr_t)file_inode(asma->file)->i_ino;
		mutex_unlock(&ashmem_mutex);
		if (copy_to_user(compat_ptr(arg), &ino, sizeof(ino)))
			return -EFAULT;
		return 0;
	}
	}
	return ashmem_ioctl(file, cmd, arg);
}
#endif

static void ashmem_show_fdinfo(struct seq_file *m, struct file *file)
{
	struct ashmem_area *asma = file->private_data;

	mutex_lock(&ashmem_mutex);
	if (asma->file)
		seq_printf(m, "inode:\t%ld\n", file_inode(asma->file)->i_ino);
	if (asma->name[ASHMEM_NAME_PREFIX_LEN] != '\0')
		seq_printf(m, "name:\t%s\n", asma->name + ASHMEM_NAME_PREFIX_LEN);
	seq_printf(m, "size\t%zu\n", asma->size);
	mutex_unlock(&ashmem_mutex);
}

static const struct file_operations ashmem_fops = {
	.owner = THIS_MODULE,
	.open = ashmem_open,
	.release = ashmem_release,
	.read_iter = ashmem_read_iter,
	.llseek = ashmem_llseek,
	.mmap = ashmem_mmap,
	.unlocked_ioctl = ashmem_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = ashmem_compat_ioctl,
#endif
	.show_fdinfo = ashmem_show_fdinfo,
};

static struct miscdevice ashmem_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "ashmem",
	.fops = &ashmem_fops,
	.mode = 0666,
};

static int __init ashmem_init(void)
{
	int ret;

	ashmem_shrinker = shrinker_alloc(0, "ashmem");
	if (!ashmem_shrinker)
		return -ENOMEM;
	ashmem_shrinker->count_objects = ashmem_shrink_count;
	ashmem_shrinker->scan_objects = ashmem_shrink_scan;
	ashmem_shrinker->seeks = DEFAULT_SEEKS;
	shrinker_register(ashmem_shrinker);

	ret = misc_register(&ashmem_misc);
	if (ret) {
		shrinker_free(ashmem_shrinker);
		pr_err("ashmem_linux: failed to register misc device (%d)\n", ret);
		return ret;
	}

	pr_info("ashmem_linux: /dev/ashmem initialized\n");
	return 0;
}

static void __exit ashmem_exit(void)
{
	misc_deregister(&ashmem_misc);
	shrinker_free(ashmem_shrinker);
}

module_init(ashmem_init);
module_exit(ashmem_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Android /dev/ashmem compatibility driver for Linux 6.12");
