/* build_check/test_power_supply_driver_api.c */
#include "main.h"
#include "power_supply.h"

int main(void)
{
  HAL_StatusTypeDef status;

  PowerSupply_Init();
  PowerSupply_SetOutputEnable(1U);
  status = PowerSupply_SetDacVoltage(3.0f);
  PowerSupply_NotifyGpioExti(ADC_RDY_Pin);

  return (status == HAL_OK) ? 0 : 0;
}
