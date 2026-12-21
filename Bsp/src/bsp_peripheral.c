#include "bsp.h"




/**
*
*@brief 
*@notice
*@param
*
**/
void power_on_ctrl_init_handler(void)
{
    fan_adjust_high_speed();
	PLASMA_CTRL_ON();
	TEC_CTRL_ON() ;
	WATER_PUMP_CTRL_OFF();
}






void power_off_ctrl_handler(void)
{

	PLASMA_CTRL_OFF();
	TEC_CTRL_OFF();
	WATER_PUMP_CTRL_OFF();

}



/**
  * @brief  UC-01 mainboard of AI function
  * @note  
  * @param: 
  *
**/
void ai_set_status(bool idata)    // 1--开启, 0- 关闭
{
    if(idata == true){
      LED_AI_ON();
	  gpro_t.g_plasma_flag = true;
	  gpro_t.g_tec_flag = true;
	  gpro_t.g_fan_speed = 3;
	  if(cycle_timer_t.wr_rest_ten_minutes_flag  == false && gpro_t.fan_warning_f ==0 && gpro_t.water_pos_warning_flag ==0){
	     fan_adjust_high_speed(); 	
	  }
	  
	  PLASMA_CTRL_ON();
	  LED_PLASMA_ON();

	 }
	 else{
       LED_AI_OFF();

	 }
}

/**
*
*@brief 
*@notice
*@param
*@retrval 
*
**/






/**
*
*@brief 
*@notice
*@param
*@retrval 
*
**/


/**
*
*@brief 
*@notice
*@param
*
**/


/**
*
*@brief 
*@notice
*@param
*
**/





