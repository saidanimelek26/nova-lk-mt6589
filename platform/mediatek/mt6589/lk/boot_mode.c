/*
 * Copyright (c) 2008-2009 Travis Geiselbrecht
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files
 * (the "Software"), to deal in the Software without restriction,
 * including without limitation the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */


/*This file implements MTK boot mode.*/

#include <sys/types.h>
#include <debug.h>
#include <err.h>
#include <reg.h>

#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mt_reg_base.h>

#ifdef MTK_NOVA_BOOT_MENU
#include <platform/mtk_wdt.h>
#include <platform/mt_leds.h>
#include <platform/mt_disp_drv.h>
extern void nova_boot_menu(void);
#endif



// global variable for specifying boot mode (default = NORMAL)
BOOTMODE g_boot_mode = NORMAL_BOOT;
#ifdef MTK_KERNEL_POWER_OFF_CHARGING
extern BOOL kernel_power_off_charging_detection(void);
#endif
#ifdef MTK_NOVA_BOOT_MENU
static void nova_boot_menu_hook(void)
{
	int show = (g_boot_mode == NORMAL_BOOT);

#ifdef MTK_KERNEL_POWER_OFF_CHARGING
	if (g_boot_mode == KERNEL_POWER_OFF_CHARGING_BOOT ||
	    g_boot_mode == LOW_POWER_OFF_CHARGING_BOOT)
		show = 1;
#endif

	if (!show)
		return;

	printf("[NOVA] entering boot menu (mode %d)\n", g_boot_mode);
	mtk_wdt_disable();
	mt_disp_power(TRUE);
	mt_disp_wait_idle();
	mt65xx_backlight_on();
	nova_boot_menu();
	/* Leave the watchdog off for the kernel handoff: LK arms it with a
	 * 10 s timeout, which is shorter than the kernel boot time. */
	mtk_wdt_disable();
	printf("[NOVA] boot mode after menu = %d\n", g_boot_mode);
}
#endif

BOOL meta_mode_check(void)
{
	if(g_boot_mode == META_BOOT || g_boot_mode == ADVMETA_BOOT || g_boot_mode ==ATE_FACTORY_BOOT || g_boot_mode == FACTORY_BOOT)
	{
	  return TRUE;
	}
	else
	{	return FALSE;
	}
}


// check the boot mode : (1) meta mode or (2) recovery mode ...
void boot_mode_select(void)
{
#ifdef MTK_NOVA_BOOT_MENU
    printf("[NOVA] Nova boot menu image active\n");
#endif

    if (meta_detection())
    {
      return;
    }

#if defined (HAVE_LK_TEXT_MENU)
    if(Check_RTC_PDN1_bit13())
    {
      printf("[FASTBOOT] reboot to boot loader\n");
      g_boot_mode = FASTBOOT;
      Set_Clr_RTC_PDN1_bit13(false);
   	  return;
    }
    if (factory_detection())
    {
      return;
    }
    if(boot_menu_detection())//recovery, fastboot, normal boot.
    {
        return;
    }
    recovery_detection();
#else
//#ifdef MTK_FASTBOOT_SUPPORT
//    if(fastboot_trigger())
//    {
//      return;
//    }
//#endif
    if (factory_detection())
    {
      return;
    }
    if(recovery_detection())
    {
      //**************************************
  		//* CHECK IMAGE
  		//**************************************
  		if(DRV_Reg32(0x40002300)==0xE92D4800)
  		{
  		  printf(" > do recovery_check\n");
  			//jump(0x40002300);
  		}
  		else
  		{
  		  printf(" > bypass recovery_check\n");
  		}
    	return;
    }
#endif
#ifdef MTK_KERNEL_POWER_OFF_CHARGING
	if(kernel_power_off_charging_detection())
	{
		printf(" < Kernel Power Off Charging Detection Ok> \n");
#ifdef MTK_NOVA_BOOT_MENU
		nova_boot_menu_hook();
#endif
		return;
	}
	else
	{
		printf("< Kernel Enter Normal Boot > \n");
	}
#endif

#ifdef MTK_NOVA_BOOT_MENU
	nova_boot_menu_hook();
#endif
}

CHIP_VER get_chip_eco_ver(void) /* TO BE REMOVED*/
{   
    return DRV_Reg32(APHW_VER);
}

unsigned int get_chip_sw_ver_code(void)
{  
    return DRV_Reg32(APSW_VER);
}

CHIP_SW_VER mt_get_chip_sw_ver(void)
{
    return (CHIP_SW_VER)get_chip_sw_ver_code();
}
