/* Реестр команд консоли. Перечня команд здесь нет намеренно: каждая объявляет
 * себя сама через SHELL_COMMAND() рядом со своим описанием, а линкер собирает
 * записи в непрерывный массив - см. секцию .shell_commands в
 * toolchain/stm32h743xihx_flash.ld. */

#include "shell_commands.h"

/* Границы массива расставляет линкер. Объявлены массивами, а не указателями:
 * так вычитание даёт число записей, а не разницу адресов в байтах. */
extern const WshShellCmd_t* const _sshell_commands[];
extern const WshShellCmd_t* const _eshell_commands[];

bool Shell_Commands_Init(WshShell_t* pShell) {
    const WshShell_Size_t count =
        (WshShell_Size_t)(_eshell_commands - _sshell_commands);

    /* Приведение снимает const с элементов массива: WshShellCmd_Attach()
     * принимает указатели неконстантными, хотя в массив не пишет. */
    const WshShellCmd_t** pcCmdTable = (const WshShellCmd_t**)_sshell_commands;

    return WshShellRetState_TranslateToProject(
        WshShellCmd_Attach(&(pShell->Commands), pcCmdTable, count));
}
