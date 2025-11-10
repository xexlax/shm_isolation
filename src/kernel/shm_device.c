/*
 * 字符设备驱动
 * 提供用户态接口访问共享内存API
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/errno.h>
#include <linux/slab.h>
#include <linux/ioctl.h>
#include <linux/sched.h>

#define SHM_DEVICE_NAME "shm_isolation"
#define SHM_DEVICE_CLASS "shm"
#define SHM_DEVICE_MINOR 0

/* 用户态请求结构 */
struct shm_slot_request {
    u64 token;
    u32 subslot_size;
};

struct shm_subslot_req {
    u64 sbase;
    u64 sseed;
    u32 idx;
    u64 addr;  /* 输出：地址 */
};

struct shm_slot_release {
    u64 sbase;
    u64 sseed;
};

struct shm_slot_extend {
    u64 sbase;
    u64 sseed;
    struct shm_slot_info new_info;
};

struct shm_seed_register {
    u64 sbase;
    u64 sseed;
    pid_t pid;
};

/* IOCTL命令定义 */
#define SHM_IOC_MAGIC 'S'
#define SHM_IOC_REQUEST_SLOT     _IOWR(SHM_IOC_MAGIC, 1, struct shm_slot_info)
#define SHM_IOC_GET_SUBSLOT_ADDR _IOWR(SHM_IOC_MAGIC, 2, struct shm_subslot_req)
#define SHM_IOC_RELEASE_SUBSLOT  _IOW(SHM_IOC_MAGIC, 3, struct shm_subslot_req)
#define SHM_IOC_RELEASE_SLOT     _IOW(SHM_IOC_MAGIC, 4, struct shm_slot_release)
#define SHM_IOC_EXTEND_SLOT      _IOWR(SHM_IOC_MAGIC, 5, struct shm_slot_extend)
#define SHM_IOC_REGISTER_SEED    _IOW(SHM_IOC_MAGIC, 6, struct shm_seed_register)
#define SHM_IOC_UNREGISTER_SEED  _IOW(SHM_IOC_MAGIC, 7, struct shm_seed_register)
#define SHM_IOC_MAX 7

static int shm_major;
static struct class *shm_class;
static struct device *shm_device;
static struct cdev shm_cdev;

/* 设备文件操作 */
static int shm_open(struct inode *inode, struct file *file)
{
    pr_info("SHM: Device opened\n");
    return 0;
}

static int shm_release(struct inode *inode, struct file *file)
{
    pr_info("SHM: Device closed\n");
    return 0;
}

static long shm_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    void __user *argp = (void __user *)arg;
    long ret = 0;
    
    switch (cmd) {
    case SHM_IOC_REQUEST_SLOT: {
        struct shm_slot_info info;
        u64 token;
        u32 subslot_size;
        
        /* 从用户空间读取token和subslot_size */
        if (copy_from_user(&token, argp, sizeof(token)))
            return -EFAULT;
        if (copy_from_user(&subslot_size, (char *)argp + sizeof(token), sizeof(subslot_size)))
            return -EFAULT;
        
        ret = shm_request_slot(token, subslot_size, &info);
        if (ret == 0) {
            if (copy_to_user(argp, &info, sizeof(info)))
                return -EFAULT;
        }
        break;
    }
    
    case SHM_IOC_GET_SUBSLOT_ADDR: {
        struct shm_subslot_req req;
        void *addr;
        
        if (copy_from_user(&req, argp, sizeof(req)))
            return -EFAULT;
        
        addr = shm_get_subslot_addr(req.sbase, req.sseed, req.idx);
        if (addr) {
            req.addr = (u64)(uintptr_t)addr;
            if (copy_to_user(argp, &req, sizeof(req)))
                return -EFAULT;
            ret = 0;
        } else {
            ret = -EINVAL;
        }
        break;
    }
    
    case SHM_IOC_RELEASE_SUBSLOT: {
        struct shm_subslot_req req;
        
        if (copy_from_user(&req, argp, sizeof(req)))
            return -EFAULT;
        
        ret = shm_release_subslot(req.sbase, req.sseed, req.idx);
        break;
    }
    
    case SHM_IOC_RELEASE_SLOT: {
        struct shm_slot_release req;
        
        if (copy_from_user(&req, argp, sizeof(req)))
            return -EFAULT;
        
        ret = shm_release_slot(req.sbase, req.sseed);
        break;
    }
    
    case SHM_IOC_EXTEND_SLOT: {
        struct shm_slot_extend req;
        
        if (copy_from_user(&req, argp, sizeof(req)))
            return -EFAULT;
        
        ret = shm_extend_slot(req.sbase, req.sseed, &req.new_info);
        if (ret == 0) {
            if (copy_to_user(argp, &req, sizeof(req)))
                return -EFAULT;
        }
        break;
    }
    
    case SHM_IOC_REGISTER_SEED: {
        struct shm_seed_register req;
        pid_t pid;
        
        if (copy_from_user(&req, argp, sizeof(req)))
            return -EFAULT;
        
        /* 使用当前进程PID（如果用户态传入0） */
        pid = req.pid ? req.pid : current->pid;
        
        ret = shm_register_seed(req.sbase, req.sseed, pid);
        break;
    }
    
    case SHM_IOC_UNREGISTER_SEED: {
        struct shm_seed_register req;
        pid_t pid;
        
        if (copy_from_user(&req, argp, sizeof(req)))
            return -EFAULT;
        
        /* 使用当前进程PID（如果用户态传入0） */
        pid = req.pid ? req.pid : current->pid;
        
        ret = shm_unregister_seed(req.sbase, req.sseed, pid);
        break;
    }
    
    default:
        ret = -ENOTTY;
        break;
    }
    
    return ret;
}

static const struct file_operations shm_fops = {
    .owner = THIS_MODULE,
    .open = shm_open,
    .release = shm_release,
    .unlocked_ioctl = shm_ioctl,
};

/* 初始化字符设备 */
int __init shm_device_init(void)
{
    dev_t dev;
    int ret;
    
    /* 分配设备号 */
    ret = alloc_chrdev_region(&dev, SHM_DEVICE_MINOR, 1, SHM_DEVICE_NAME);
    if (ret < 0) {
        pr_err("SHM: Failed to allocate chrdev region\n");
        return ret;
    }
    
    shm_major = MAJOR(dev);
    
    /* 初始化cdev */
    cdev_init(&shm_cdev, &shm_fops);
    shm_cdev.owner = THIS_MODULE;
    
    /* 添加cdev */
    ret = cdev_add(&shm_cdev, dev, 1);
    if (ret < 0) {
        pr_err("SHM: Failed to add cdev\n");
        unregister_chrdev_region(dev, 1);
        return ret;
    }
    
    /* 创建设备类 */
    shm_class = class_create(SHM_DEVICE_CLASS);
    if (IS_ERR(shm_class)) {
        pr_err("SHM: Failed to create device class\n");
        cdev_del(&shm_cdev);
        unregister_chrdev_region(dev, 1);
        return PTR_ERR(shm_class);
    }
    
    /* 创建设备文件 */
    shm_device = device_create(shm_class, NULL, dev, NULL, SHM_DEVICE_NAME);
    if (IS_ERR(shm_device)) {
        pr_err("SHM: Failed to create device\n");
        class_destroy(shm_class);
        cdev_del(&shm_cdev);
        unregister_chrdev_region(dev, 1);
        return PTR_ERR(shm_device);
    }
    
    pr_info("SHM: Device created: /dev/%s (major %d)\n", 
            SHM_DEVICE_NAME, shm_major);
    
    return 0;
}

/* 清理字符设备 */
void shm_device_cleanup(void)
{
    dev_t dev = MKDEV(shm_major, SHM_DEVICE_MINOR);
    
    if (shm_device) {
        device_destroy(shm_class, dev);
    }
    
    if (shm_class) {
        class_destroy(shm_class);
    }
    
    cdev_del(&shm_cdev);
    unregister_chrdev_region(dev, 1);
    
    pr_info("SHM: Device removed\n");
}

EXPORT_SYMBOL(shm_device_init);
EXPORT_SYMBOL(shm_device_cleanup);

