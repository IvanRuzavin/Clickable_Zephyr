/* Lesson 09: making things crash ON PURPOSE, and reading what Zephyr tells you.
 * Shell commands:
 *   crash null      -> read from address 0 (bus fault / MPU fault)
 *   crash stack     -> infinite recursion (stack overflow, caught by MPU guard)
 *   crash assert    -> failed __ASSERT
 *   crash divzero   -> integer division by zero (usage fault)
 */
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/init.h>
#include <cmsis_core.h>

static volatile int zero;

/* Intentional: tell GCC we know this recursion never ends. */
#pragma GCC diagnostic ignored "-Winfinite-recursion"
static int recurse(int depth)
{
	volatile char big[64];

	big[0] = (char)depth;
	return recurse(depth + 1) + big[0];
}

static int cmd_null(const struct shell *sh, size_t argc, char **argv)
{
	int v;

	shell_print(sh, "reading *(int *)0 ...");
	v = *(volatile int *)0;
	shell_print(sh, "...no crash! value 0x%08x (that's flash: NULL detection is off)", v);
	return 0;
}

static int cmd_stack(const struct shell *sh, size_t argc, char **argv)
{
	shell_print(sh, "recursing forever ...");
	return recurse(0);
}

static int cmd_assert(const struct shell *sh, size_t argc, char **argv)
{
	__ASSERT(argc > 99, "argc was %d, expected > 99", (int)argc);
	return 0;
}

static int cmd_divzero(const struct shell *sh, size_t argc, char **argv)
{
	shell_print(sh, "10 / 0 = %d", 10 / zero);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(crash_cmds,
	SHELL_CMD(null, NULL, "NULL pointer read", cmd_null),
	SHELL_CMD(stack, NULL, "Stack overflow", cmd_stack),
	SHELL_CMD(assert, NULL, "Failed assertion", cmd_assert),
	SHELL_CMD(divzero, NULL, "Division by zero", cmd_divzero),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(crash, &crash_cmds, "Crash the board on purpose", NULL);

/* Cortex-M only traps integer division by zero if DIV_0_TRP is set. */
static int enable_div0_trap(void)
{
	SCB->CCR |= SCB_CCR_DIV_0_TRP_Msk;
	return 0;
}
SYS_INIT(enable_div0_trap, APPLICATION, 0);

int main(void)
{
	printk("Lesson 09 ready. Type 'crash' + TAB.\n");
	return 0;
}
