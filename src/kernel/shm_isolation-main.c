/*
 * 内存隔离保护模块
 * 实现RedZone设置、页表权限管理和异常处理
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

extern int shm_device_init(void);
extern void shm_device_cleanup(void);
extern void shm_mapping_cleanup(void);

/* 模块初始化 */
static int __init shm_isolation_init(void)
{
    int ret;
    
    pr_info("SHM Isolation Module: Loading...\n");
    
    /* 初始化共享内存池 */
    ret = shm_pool_init();
    if (ret) {
        pr_err("SHM Isolation: Failed to initialize pool, err=%d\n", ret);
        return ret;
    }
    
    /* 初始化字符设备 */
    ret = shm_device_init();
    if (ret) {
        pr_err("SHM Isolation: Failed to initialize device, err=%d\n", ret);
        shm_pool_cleanup();
        return ret;
    }
    
    pr_info("SHM Isolation Module: Loaded successfully\n");
    return 0;
}

/* 模块清理 */
static void __exit shm_isolation_exit(void)
{
    pr_info("SHM Isolation Module: Unloading...\n");
    
    /* 清理字符设备 */
    shm_device_cleanup();
    
    /* 清理地址映射 */
    shm_mapping_cleanup();
    
    /* 清理共享内存池 */
    shm_pool_cleanup();
    
    pr_info("SHM Isolation Module: Unloaded\n");
}

module_init(shm_isolation_init);
module_exit(shm_isolation_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("SHM Isolation Project");
MODULE_DESCRIPTION("High-performance fine-grained strongly-isolated shared memory");
MODULE_VERSION("0.1");

