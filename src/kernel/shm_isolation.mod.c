#include <linux/module.h>
#define INCLUDE_VERMAGIC
#include <linux/build-salt.h>
#include <linux/elfnote-lto.h>
#include <linux/export-internal.h>
#include <linux/vermagic.h>
#include <linux/compiler.h>

#ifdef CONFIG_UNWINDER_ORC
#include <asm/orc_header.h>
ORC_HEADER;
#endif

BUILD_SALT;
BUILD_LTO_INFO;

MODULE_INFO(vermagic, VERMAGIC_STRING);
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

#ifdef CONFIG_RETPOLINE
MODULE_INFO(retpoline, "Y");
#endif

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

SYMBOL_CRC(shm_pool_init, 0x1d203775, "");
SYMBOL_CRC(shm_pool_cleanup, 0x7d3328fe, "");
SYMBOL_CRC(alloc_contiguous_sublots, 0x5d7036a2, "");
SYMBOL_CRC(free_contiguous_sublots, 0x23ec66c2, "");
SYMBOL_CRC(get_subslot_physical_addr, 0x6a5d3675, "");
SYMBOL_CRC(shm_alloc, 0x702d8d29, "");
SYMBOL_CRC(shm_free, 0x25fcf15d, "");
SYMBOL_CRC(shm_get_address, 0x69589925, "");
SYMBOL_CRC(shm_request_slot, 0x3fb66a09, "");
SYMBOL_CRC(shm_get_subslot_addr, 0xe75477ff, "");
SYMBOL_CRC(shm_release_subslot, 0xa1a8bfb1, "");
SYMBOL_CRC(shm_release_slot, 0xa25d7710, "");
SYMBOL_CRC(shm_extend_slot, 0x1299699c, "");
SYMBOL_CRC(shm_device_init, 0x3af9fbfa, "");
SYMBOL_CRC(shm_device_cleanup, 0x770409e5, "");
SYMBOL_CRC(shm_map_physical_to_virtual, 0x266ac7ee, "");
SYMBOL_CRC(shm_map_virtual_to_physical, 0x6fb6b1f1, "");
SYMBOL_CRC(shm_unmap_physical, 0x4035e092, "");
SYMBOL_CRC(shm_mapping_cleanup, 0xcafa920f, "");
SYMBOL_CRC(shm_alloc_slot_svma, 0x4fb7bae7, "");
SYMBOL_CRC(shm_free_slot_svma, 0x17e5d46f, "");
SYMBOL_CRC(shm_register_seed, 0x6895aab0, "");
SYMBOL_CRC(shm_unregister_seed, 0x60fa4af2, "");
SYMBOL_CRC(shm_check_access, 0xb553e0a7, "");
SYMBOL_CRC(shm_cleanup_slot_access, 0xb70f0fef, "");

static const char ____versions[]
__used __section("__versions") =
	"\x1c\x00\x00\x00\x2b\x2f\xec\xe3"
	"alloc_chrdev_region\0"
	"\x18\x00\x00\x00\xff\xa6\x4d\x7b"
	"__init_rwsem\0\0\0\0"
	"\x18\x00\x00\x00\xc2\x9c\xc4\x13"
	"_copy_from_user\0"
	"\x18\x00\x00\x00\xe3\xe5\x01\x99"
	"class_destroy\0\0\0"
	"\x10\x00\x00\x00\xba\x0c\x7a\x03"
	"kfree\0\0\0"
	"\x14\x00\x00\x00\x64\xe9\x7e\x89"
	"pcpu_hot\0\0\0\0"
	"\x18\x00\x00\x00\x19\x66\x52\xa5"
	"rb_insert_color\0"
	"\x20\x00\x00\x00\x0b\x05\xdb\x34"
	"_raw_spin_lock_irqsave\0\0"
	"\x14\x00\x00\x00\xbb\x6d\xfb\xbd"
	"__fentry__\0\0"
	"\x10\x00\x00\x00\x7e\x3a\x2c\x12"
	"_printk\0"
	"\x1c\x00\x00\x00\xcb\xf6\xfd\xf0"
	"__stack_chk_fail\0\0\0\0"
	"\x18\x00\x00\x00\x00\x74\x7a\xe0"
	"__free_pages\0\0\0\0"
	"\x28\x00\x00\x00\xb3\x1c\xa2\x87"
	"__ubsan_handle_out_of_bounds\0\0\0\0"
	"\x1c\x00\x00\x00\x5e\xd7\xd8\x7c"
	"page_offset_base\0\0\0\0"
	"\x14\x00\x00\x00\x95\x76\xdc\xa2"
	"cdev_add\0\0\0\0"
	"\x14\x00\x00\x00\xd2\x19\xbc\x57"
	"down_write\0\0"
	"\x14\x00\x00\x00\x25\x7a\x80\xce"
	"up_write\0\0\0\0"
	"\x18\x00\x00\x00\xf9\x31\xa1\x23"
	"device_create\0\0\0"
	"\x18\x00\x00\x00\x73\xe0\x38\x00"
	"class_create\0\0\0\0"
	"\x1c\x00\x00\x00\x63\xa5\x03\x4c"
	"random_kmalloc_seed\0"
	"\x14\x00\x00\x00\x2b\x65\x9b\x4d"
	"rb_erase\0\0\0\0"
	"\x14\x00\x00\x00\xb0\x28\x9d\x4c"
	"phys_base\0\0\0"
	"\x18\x00\x00\x00\x20\x2e\xd1\x9e"
	"kmalloc_large\0\0\0"
	"\x24\x00\x00\x00\x70\xce\x5c\xd3"
	"_raw_spin_unlock_irqrestore\0"
	"\x10\x00\x00\x00\xc5\x8f\x57\xfb"
	"memset\0\0"
	"\x1c\x00\x00\x00\xca\x39\x82\x5b"
	"__x86_return_thunk\0\0"
	"\x18\x00\x00\x00\xe1\xbe\x10\x6b"
	"_copy_to_user\0\0\0"
	"\x14\x00\x00\x00\xc2\x84\xe7\xec"
	"rb_first\0\0\0\0"
	"\x14\x00\x00\x00\xa1\x19\x8b\x66"
	"down_read\0\0\0"
	"\x18\x00\x00\x00\x6c\x1e\x65\x97"
	"vmemmap_base\0\0\0\0"
	"\x10\x00\x00\x00\x97\x82\x9e\x99"
	"vfree\0\0\0"
	"\x24\x00\x00\x00\x33\xb3\x91\x60"
	"unregister_chrdev_region\0\0\0\0"
	"\x14\x00\x00\x00\x97\xde\xb4\x9e"
	"alloc_pages\0"
	"\x18\x00\x00\x00\xf2\x79\x84\x2f"
	"device_destroy\0\0"
	"\x1c\x00\x00\x00\x65\x62\xf5\x2c"
	"__dynamic_pr_debug\0\0"
	"\x1c\x00\x00\x00\x09\x37\xed\x41"
	"get_random_bytes\0\0\0\0"
	"\x18\x00\x00\x00\x19\x4e\x00\x34"
	"kmalloc_trace\0\0\0"
	"\x2c\x00\x00\x00\xc6\xfa\xb1\x54"
	"__ubsan_handle_load_invalid_value\0\0\0"
	"\x10\x00\x00\x00\x8f\x68\xee\xd6"
	"vmalloc\0"
	"\x10\x00\x00\x00\xa2\x54\xb9\x53"
	"up_read\0"
	"\x14\x00\x00\x00\x24\x87\x65\x5c"
	"cdev_init\0\0\0"
	"\x14\x00\x00\x00\x45\x3a\x23\xeb"
	"__kmalloc\0\0\0"
	"\x18\x00\x00\x00\x52\x57\xa3\x91"
	"kmalloc_caches\0\0"
	"\x14\x00\x00\x00\xb1\xd2\x8d\xd5"
	"cdev_del\0\0\0\0"
	"\x18\x00\x00\x00\x3a\x0a\xd8\xfc"
	"module_layout\0\0\0"
	"\x00\x00\x00\x00\x00\x00\x00\x00";

MODULE_INFO(depends, "");


MODULE_INFO(srcversion, "027F18B6BBF2885DC6615D3");
