/* psb_ku.S - imports of the two functions of the custom firmware's KUBridge library that the benches call. Written with
 * PSPSDK's import macros; no library of a custom-firmware SDK is linked. The numbers are the library attribute and the
 * function ids. */
	.set noreorder

#include "pspimport.s"

	IMPORT_START "KUBridge",0x40090000
	IMPORT_FUNC  "KUBridge",0x9060F69D,kuKernelCall
	IMPORT_FUNC  "KUBridge",0x24331850,kuKernelGetModel
