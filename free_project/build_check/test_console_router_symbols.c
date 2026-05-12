#include "console_router.h"

int main(void)
{
  ConsoleRouter_Init();
  ConsoleRouter_Process();
  ConsoleRouter_RxCpltCallback(&huart1);
  ConsoleRouter_ErrorCallback(&huart1);
  return 0;
}
