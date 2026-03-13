#include <linux/module.h>
#include <linux/export-internal.h>
#include <linux/compiler.h>

MODULE_INFO(name, KBUILD_MODNAME);

__visible struct module __this_module
__section(".gnu.linkonce.this_module") = {
	.name = KBUILD_MODNAME,
	.init = init_module,
#ifdef CONFIG_MODULE_UNLOAD
	.exit = cleanup_module,
#endif
	.arch = MODULE_ARCH_INIT,
};

KSYMTAB_FUNC(shm_pool_init, "", "");
KSYMTAB_FUNC(shm_pool_cleanup, "", "");
KSYMTAB_FUNC(alloc_contiguous_sublots, "", "");
KSYMTAB_FUNC(free_contiguous_sublots, "", "");
KSYMTAB_FUNC(get_subslot_physical_addr, "", "");
KSYMTAB_FUNC(shm_alloc, "", "");
KSYMTAB_FUNC(shm_free, "", "");
KSYMTAB_FUNC(shm_get_address, "", "");
KSYMTAB_FUNC(shm_request_slot, "", "");
KSYMTAB_FUNC(shm_get_subslot_addr, "", "");
KSYMTAB_FUNC(shm_release_subslot, "", "");
KSYMTAB_FUNC(shm_release_slot, "", "");
KSYMTAB_FUNC(shm_extend_slot, "", "");
KSYMTAB_FUNC(shm_device_init, "", "");
KSYMTAB_FUNC(shm_device_cleanup, "", "");
KSYMTAB_FUNC(shm_map_physical_to_virtual, "", "");
KSYMTAB_FUNC(shm_map_virtual_to_physical, "", "");
KSYMTAB_FUNC(shm_unmap_physical, "", "");
KSYMTAB_FUNC(shm_mapping_cleanup, "", "");
KSYMTAB_FUNC(shm_alloc_slot_svma, "", "");
KSYMTAB_FUNC(shm_free_slot_svma, "", "");
KSYMTAB_FUNC(shm_register_seed, "", "");
KSYMTAB_FUNC(shm_unregister_seed, "", "");
KSYMTAB_FUNC(shm_check_access, "", "");
KSYMTAB_FUNC(shm_cleanup_slot_access, "", "");
KSYMTAB_FUNC(shm_mmap_slot_ctx, "", "");
KSYMTAB_FUNC(shm_slot_mmap_size, "", "");
KSYMTAB_FUNC(shm_get_vm_ops, "", "");

SYMBOL_CRC(shm_pool_init, 0x7851be11, "");
SYMBOL_CRC(shm_pool_cleanup, 0xd272d446, "");
SYMBOL_CRC(alloc_contiguous_sublots, 0xa2366910, "");
SYMBOL_CRC(free_contiguous_sublots, 0xddbc24eb, "");
SYMBOL_CRC(get_subslot_physical_addr, 0xc563f93c, "");
SYMBOL_CRC(shm_alloc, 0xda05ac36, "");
SYMBOL_CRC(shm_free, 0x70b9c14b, "");
SYMBOL_CRC(shm_get_address, 0xbb78b78f, "");
SYMBOL_CRC(shm_request_slot, 0xf9c57d2a, "");
SYMBOL_CRC(shm_get_subslot_addr, 0x0d3e2480, "");
SYMBOL_CRC(shm_release_subslot, 0x952766df, "");
SYMBOL_CRC(shm_release_slot, 0xf49b86f3, "");
SYMBOL_CRC(shm_extend_slot, 0x27762f9d, "");
SYMBOL_CRC(shm_device_init, 0x7851be11, "");
SYMBOL_CRC(shm_device_cleanup, 0xd272d446, "");
SYMBOL_CRC(shm_map_physical_to_virtual, 0xf2d43e24, "");
SYMBOL_CRC(shm_map_virtual_to_physical, 0xd4aad9eb, "");
SYMBOL_CRC(shm_unmap_physical, 0xfda9d949, "");
SYMBOL_CRC(shm_mapping_cleanup, 0xd272d446, "");
SYMBOL_CRC(shm_alloc_slot_svma, 0x50bacd36, "");
SYMBOL_CRC(shm_free_slot_svma, 0xc8869faf, "");
SYMBOL_CRC(shm_register_seed, 0x34686178, "");
SYMBOL_CRC(shm_unregister_seed, 0x34686178, "");
SYMBOL_CRC(shm_check_access, 0xc6d05b0a, "");
SYMBOL_CRC(shm_cleanup_slot_access, 0xf843f465, "");
SYMBOL_CRC(shm_mmap_slot_ctx, 0x497b156e, "");
SYMBOL_CRC(shm_slot_mmap_size, 0x27b873b8, "");
SYMBOL_CRC(shm_get_vm_ops, 0x1c6a90fd, "");

static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x9f222e1e, "alloc_chrdev_region" },
	{ 0xdb5c5ac9, "__init_rwsem" },
	{ 0x092a35a2, "_copy_from_user" },
	{ 0xd710adbf, "__kmalloc_noprof" },
	{ 0x26a25e1b, "vmalloc_to_page" },
	{ 0xa1dacb42, "class_destroy" },
	{ 0xcb8b6ec6, "kfree" },
	{ 0xf5d8d228, "rb_insert_color" },
	{ 0xe1e1f979, "_raw_spin_lock_irqsave" },
	{ 0xd272d446, "__fentry__" },
	{ 0xe8213e80, "_printk" },
	{ 0xbd03ed67, "__ref_stack_chk_guard" },
	{ 0xd272d446, "__stack_chk_fail" },
	{ 0xd710adbf, "__kmalloc_large_noprof" },
	{ 0xcf119e7a, "__free_pages" },
	{ 0x90a48d82, "__ubsan_handle_out_of_bounds" },
	{ 0xbd03ed67, "page_offset_base" },
	{ 0x8ea73856, "cdev_add" },
	{ 0x74377813, "vm_insert_page" },
	{ 0xa59da3c0, "down_write" },
	{ 0xa59da3c0, "up_write" },
	{ 0xe486c4b7, "device_create" },
	{ 0x653aa194, "class_create" },
	{ 0xbd03ed67, "random_kmalloc_seed" },
	{ 0xd7a59a65, "vmalloc_noprof" },
	{ 0x2719b9fa, "const_current_task" },
	{ 0xf5d8d228, "rb_erase" },
	{ 0xbd03ed67, "phys_base" },
	{ 0x81a1a811, "_raw_spin_unlock_irqrestore" },
	{ 0xd272d446, "__x86_return_thunk" },
	{ 0x092a35a2, "_copy_to_user" },
	{ 0x50629d65, "rb_first" },
	{ 0xa59da3c0, "down_read" },
	{ 0xbd03ed67, "vmemmap_base" },
	{ 0xf1de9e85, "vfree" },
	{ 0x0bc5fb0d, "unregister_chrdev_region" },
	{ 0x1595e410, "device_destroy" },
	{ 0x23f25c0a, "__dynamic_pr_debug" },
	{ 0xc064623f, "__kmalloc_cache_noprof" },
	{ 0x7851be11, "__SCT__cond_resched" },
	{ 0xc257fae0, "alloc_pages_noprof" },
	{ 0x224a53e7, "get_random_bytes" },
	{ 0xe4de56b4, "__ubsan_handle_load_invalid_value" },
	{ 0xa59da3c0, "up_read" },
	{ 0xd5f66efd, "cdev_init" },
	{ 0xfaabfe5e, "kmalloc_caches" },
	{ 0x4e54d6ac, "cdev_del" },
	{ 0xbebe66ff, "module_layout" },
};

static const u32 ____version_ext_crcs[]
__used __section("__version_ext_crcs") = {
	0x9f222e1e,
	0xdb5c5ac9,
	0x092a35a2,
	0xd710adbf,
	0x26a25e1b,
	0xa1dacb42,
	0xcb8b6ec6,
	0xf5d8d228,
	0xe1e1f979,
	0xd272d446,
	0xe8213e80,
	0xbd03ed67,
	0xd272d446,
	0xd710adbf,
	0xcf119e7a,
	0x90a48d82,
	0xbd03ed67,
	0x8ea73856,
	0x74377813,
	0xa59da3c0,
	0xa59da3c0,
	0xe486c4b7,
	0x653aa194,
	0xbd03ed67,
	0xd7a59a65,
	0x2719b9fa,
	0xf5d8d228,
	0xbd03ed67,
	0x81a1a811,
	0xd272d446,
	0x092a35a2,
	0x50629d65,
	0xa59da3c0,
	0xbd03ed67,
	0xf1de9e85,
	0x0bc5fb0d,
	0x1595e410,
	0x23f25c0a,
	0xc064623f,
	0x7851be11,
	0xc257fae0,
	0x224a53e7,
	0xe4de56b4,
	0xa59da3c0,
	0xd5f66efd,
	0xfaabfe5e,
	0x4e54d6ac,
	0xbebe66ff,
};
static const char ____version_ext_names[]
__used __section("__version_ext_names") =
	"alloc_chrdev_region\0"
	"__init_rwsem\0"
	"_copy_from_user\0"
	"__kmalloc_noprof\0"
	"vmalloc_to_page\0"
	"class_destroy\0"
	"kfree\0"
	"rb_insert_color\0"
	"_raw_spin_lock_irqsave\0"
	"__fentry__\0"
	"_printk\0"
	"__ref_stack_chk_guard\0"
	"__stack_chk_fail\0"
	"__kmalloc_large_noprof\0"
	"__free_pages\0"
	"__ubsan_handle_out_of_bounds\0"
	"page_offset_base\0"
	"cdev_add\0"
	"vm_insert_page\0"
	"down_write\0"
	"up_write\0"
	"device_create\0"
	"class_create\0"
	"random_kmalloc_seed\0"
	"vmalloc_noprof\0"
	"const_current_task\0"
	"rb_erase\0"
	"phys_base\0"
	"_raw_spin_unlock_irqrestore\0"
	"__x86_return_thunk\0"
	"_copy_to_user\0"
	"rb_first\0"
	"down_read\0"
	"vmemmap_base\0"
	"vfree\0"
	"unregister_chrdev_region\0"
	"device_destroy\0"
	"__dynamic_pr_debug\0"
	"__kmalloc_cache_noprof\0"
	"__SCT__cond_resched\0"
	"alloc_pages_noprof\0"
	"get_random_bytes\0"
	"__ubsan_handle_load_invalid_value\0"
	"up_read\0"
	"cdev_init\0"
	"kmalloc_caches\0"
	"cdev_del\0"
	"module_layout\0"
;

MODULE_INFO(depends, "");


MODULE_INFO(srcversion, "356FD3057E98FB289B5C275");
