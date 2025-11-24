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

static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x9f222e1e, "alloc_chrdev_region" },
	{ 0xdb5c5ac9, "__init_rwsem" },
	{ 0x092a35a2, "_copy_from_user" },
	{ 0xd710adbf, "__kmalloc_noprof" },
	{ 0x690fb1ed, "class_destroy" },
	{ 0xcb8b6ec6, "kfree" },
	{ 0xf5d8d228, "rb_insert_color" },
	{ 0xe1e1f979, "_raw_spin_lock_irqsave" },
	{ 0xd272d446, "__fentry__" },
	{ 0xe8213e80, "_printk" },
	{ 0xd272d446, "__stack_chk_fail" },
	{ 0xd710adbf, "__kmalloc_large_noprof" },
	{ 0xc9b02247, "const_pcpu_hot" },
	{ 0xa254dac2, "__free_pages" },
	{ 0x90a48d82, "__ubsan_handle_out_of_bounds" },
	{ 0xbd03ed67, "page_offset_base" },
	{ 0xa5782ab4, "cdev_add" },
	{ 0xa59da3c0, "down_write" },
	{ 0xa59da3c0, "up_write" },
	{ 0x2035aec5, "device_create" },
	{ 0x3cd2d66b, "class_create" },
	{ 0xbd03ed67, "random_kmalloc_seed" },
	{ 0xd7a59a65, "vmalloc_noprof" },
	{ 0xf5d8d228, "rb_erase" },
	{ 0xbd03ed67, "phys_base" },
	{ 0x81a1a811, "_raw_spin_unlock_irqrestore" },
	{ 0x27683a56, "memset" },
	{ 0xd272d446, "__x86_return_thunk" },
	{ 0x092a35a2, "_copy_to_user" },
	{ 0x50629d65, "rb_first" },
	{ 0xa59da3c0, "down_read" },
	{ 0xbd03ed67, "vmemmap_base" },
	{ 0xf1de9e85, "vfree" },
	{ 0x0bc5fb0d, "unregister_chrdev_region" },
	{ 0x5d1ebb98, "device_destroy" },
	{ 0x23f25c0a, "__dynamic_pr_debug" },
	{ 0xe18fddbc, "__kmalloc_cache_noprof" },
	{ 0x6077a174, "alloc_pages_noprof" },
	{ 0x224a53e7, "get_random_bytes" },
	{ 0xe4de56b4, "__ubsan_handle_load_invalid_value" },
	{ 0xa59da3c0, "up_read" },
	{ 0xc130cdce, "cdev_init" },
	{ 0xfc961df9, "kmalloc_caches" },
	{ 0x0537a61b, "cdev_del" },
	{ 0xd268ca91, "module_layout" },
};

static const u32 ____version_ext_crcs[]
__used __section("__version_ext_crcs") = {
	0x9f222e1e,
	0xdb5c5ac9,
	0x092a35a2,
	0xd710adbf,
	0x690fb1ed,
	0xcb8b6ec6,
	0xf5d8d228,
	0xe1e1f979,
	0xd272d446,
	0xe8213e80,
	0xd272d446,
	0xd710adbf,
	0xc9b02247,
	0xa254dac2,
	0x90a48d82,
	0xbd03ed67,
	0xa5782ab4,
	0xa59da3c0,
	0xa59da3c0,
	0x2035aec5,
	0x3cd2d66b,
	0xbd03ed67,
	0xd7a59a65,
	0xf5d8d228,
	0xbd03ed67,
	0x81a1a811,
	0x27683a56,
	0xd272d446,
	0x092a35a2,
	0x50629d65,
	0xa59da3c0,
	0xbd03ed67,
	0xf1de9e85,
	0x0bc5fb0d,
	0x5d1ebb98,
	0x23f25c0a,
	0xe18fddbc,
	0x6077a174,
	0x224a53e7,
	0xe4de56b4,
	0xa59da3c0,
	0xc130cdce,
	0xfc961df9,
	0x0537a61b,
	0xd268ca91,
};
static const char ____version_ext_names[]
__used __section("__version_ext_names") =
	"alloc_chrdev_region\0"
	"__init_rwsem\0"
	"_copy_from_user\0"
	"__kmalloc_noprof\0"
	"class_destroy\0"
	"kfree\0"
	"rb_insert_color\0"
	"_raw_spin_lock_irqsave\0"
	"__fentry__\0"
	"_printk\0"
	"__stack_chk_fail\0"
	"__kmalloc_large_noprof\0"
	"const_pcpu_hot\0"
	"__free_pages\0"
	"__ubsan_handle_out_of_bounds\0"
	"page_offset_base\0"
	"cdev_add\0"
	"down_write\0"
	"up_write\0"
	"device_create\0"
	"class_create\0"
	"random_kmalloc_seed\0"
	"vmalloc_noprof\0"
	"rb_erase\0"
	"phys_base\0"
	"_raw_spin_unlock_irqrestore\0"
	"memset\0"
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


MODULE_INFO(srcversion, "3A10FC744459F5FA04B8881");
