#include "bsp.h"

uint8_t angle_f =1;


/**
*
*@brief  key of power
*@notice
*@param
*
**/
void key_power_short_handler(void)
{
 
	  // 1. 无论是开还是关，都要响一下蜂鸣器并翻转状态，直接提到最前面
	   beep_key_click();
	   angle_f= ANGLE_SENSOR_VALUE() ;
  
    // 2. 根据翻转后的最新状态，决定执行开机动作还是关机动作
	if (gpro_t.g_power_flag ==false) 
	{ 
	    // 最新状态为 true，说明刚刚执行了“开机”翻转
	    if(angle_f == 0){
		    gpro_t.g_power_flag  = true;
			gon_t.on_step =0;
		    power_on_led_handler();
		    power_on_ctrl_init_handler();
			SendData_Set_Command(0x01,0x01);
			tx_thread_sleep(2);
		}
		else{
           beep_angle_thresdhold_sound();

		}
	}
	else 
	{ 
       if(angle_f == 0){
	    // 最新状态为 false，说明刚刚执行了“关机”翻转
        gpro_t.g_power_flag = false;
		gon_t.off_step=0;
	    power_off_led_handler();
	    power_off_ctrl_handler();
		SendData_Set_Command(0x01,0);
	    tx_thread_sleep(2);//10ms *2 = 20ms.
       }
	   else{
           beep_angle_thresdhold_sound();

	   }
         
	}

}
/**
*
*@brief 
*@notice
*@param
*
**/
void detected_angle_handler(void)
{

   
	angle_f= ANGLE_SENSOR_VALUE() ;
	if(angle_f==1){
		beep_angle_thresdhold_sound();
	}


}

/**
*
*@brief 
*@notice
*@param
*
**/
void key_power_long_handler(void)
{


}

/**
*
*@brief 
*@notice
*@param
*
**/
void key_fan_short_handler(void)
{
   
   //if(gpro_t.g_ai_flag == true ) return;
   
 
      beep_key_click();
	  gpro_t.g_fan_speed++;
      if (gpro_t.g_fan_speed > 3 ) {
         gpro_t.g_fan_speed= 1; // 确保异常时能正确恢复到 1 档
         
      }
	  if(cycle_timer_t.wr_rest_ten_minutes_flag  == false && gpro_t.fan_warning_f == false){
	  	
        fan_speed_adjust_handler(gpro_t.g_fan_speed);
	  }

	   
	
	if(gpro_t.g_out_display_flag==1){
		  SendWifiData_To_PanelWindSpeed(gpro_t.g_fan_speed);
		  tx_thread_sleep(2);//10ms *2 = 20ms.
	
	}

   
}

/**
*
*@brief 
*@notice
*@param
*
**/
void key_plasma_short_handler(void)
{ 
   static uint8_t plasma_key_cnt = 0;
   
   beep_key_click();
   gpro_t.g_plasma_flag = !gpro_t.g_plasma_flag;
   plasma_set_status(gpro_t.g_plasma_flag);
   if(gpro_t.g_out_display_flag==1 ){
         SendData_Set_Command(0x03,gpro_t.g_plasma_flag);
		 tx_thread_sleep(2);//10ms *2 = 20ms.
    }
	
}
/**
*
*@brief 
*@notice
*@param
*
**/
void key_ai_short_handler(void)
{
   beep_key_click();
   gpro_t.g_ai_flag = !gpro_t.g_ai_flag;
   ai_set_status(gpro_t.g_ai_flag);
   if(gpro_t.g_out_display_flag==1){
        SendData_Set_Command(0x07,gpro_t.g_ai_flag);
		tx_thread_sleep(2);
   	}	  

}
/**
*
*@brief 
*@notice
*@param
*
**/
void key_water_long_handler(void)
{
	if(gpro_t.g_water_pump_flag == true){
		
       WATER_PUMP_CTRL_ON() ;

	}
	else{
       WATER_PUMP_CTRL_OFF();

	}

}
/**
*
*@brief 
*@notice
*@param
*
**/
void ai_model_handler(void)
{

    if(gpro_t.g_water_pump_flag == true || gpro_t.fan_warning_f == true)  return;

    if(gpro_t.g_ai_flag == true){

        gpro_t.g_fan_speed = 3;
		gpro_t.g_plasma_flag = true;
        gpro_t.tec_control_flag = true;
		
      if(cycle_timer_t.wr_rest_ten_minutes_flag  ==false ){
			
			fan_adjust_high_speed();
			PLASMA_CTRL_ON();
			if(gpro_t.tec_control_flag == true && gpro_t.water_pos_warning_flag ==false && gpro_t.environment_high_temperature_flag == false)TEC_CTRL_ON();
	  }
	  
   }

    WATER_PUMP_CTRL_OFF() ;

 	
  
}

#if 0
void rx_power_on_init_handler(void)
{
   // 1. 无论是开还是关，都要响一下蜂鸣器并翻转状态，直接提到最前面
	 
	  angle_f= ANGLE_SENSOR_VALUE() ;
  
    // 2. 根据翻转后的最新状态，决定执行开机动作还是关机动作
	if(angle_f == 0)//if (gpro_t.g_power_flag ==false) 
	{ 
         // 1. 只有在当前是“关机状态”时，才执行一次开机初始化动作（防止重复初始化）
	     if(gpro_t.g_power_flag ==false){
		      
			beep_key_click();
			SendWifiData_Answer_Cmd(0x01,0x01);
		    tx_thread_sleep(2);
		    gpro_t.g_power_flag  = true;
			gon_t.on_step =0;
		    power_on_led_handler();
		    power_on_ctrl_init_handler();
		 }
		 else if(gpro_t.g_power_flag == true){




		}
		
	}
	else{
          
			// 机身倾斜，拒绝开机
	        beep_angle_thresdhold_sound();
	        
	        // 依然回复当前真实状态（0x00 关机），让显示板知道已收到指令并停止重发，且保持界面为关机
	        SendWifiData_Answer_Cmd(0x01, 0x00);
	        tx_thread_sleep(2);

	}
}
#else 
void rx_power_on_init_handler(void)
{
    static uint32_t last_power_on_tick = 0; // 记录上次有效接收开机指令的时间戳
    uint32_t now_tick = tx_time_get();

    angle_f = ANGLE_SENSOR_VALUE();
  
    if (angle_f == 0)
    { 
        // 1. 当前处于“关机状态”：正常执行首次开机流程
        if (gpro_t.g_power_flag == false)
        {
            last_power_on_tick = now_tick; // 记录本次开机时间
            
            beep_key_click();
            SendWifiData_Answer_Cmd(0x01, 0x01);
            tx_thread_sleep(2);
            
            gpro_t.g_power_flag = true;
            gon_t.on_step = 0;
            power_on_led_handler();
            power_on_ctrl_init_handler();
        }
        // 2. 当前已经是“开机状态”：区分【短时重发/误触】与【重新开机】
        else if (gpro_t.g_power_flag == true)
        {
            // 情况A：1秒内（100 ticks）连续收到开机指令
            // 判定为：按键板未收到ACK触发的200ms重发，或用户手抖连按
            if ((now_tick - last_power_on_tick) < 100) 
            {
                // 静默补发一次ACK（通知显示板同步状态并停止重发），不响蜂鸣器，不重置系统状态
                SendWifiData_Answer_Cmd(0x01, 0x01);
                tx_thread_sleep(2);
            }
            // 情况B：距离上次开机已超过1秒，说明显示板刚上电/状态不同步，或明确要求重新开机
            else 
            {
                last_power_on_tick = now_tick; // 刷新时间戳，防止紧接着的200ms重发再次触发
                
                beep_key_click();
                SendWifiData_Answer_Cmd(0x01, 0x01);
                tx_thread_sleep(2);
                
                // 重新执行开机状态机与外设初始化
                gon_t.on_step = 0;
                power_on_led_handler();
                power_on_ctrl_init_handler();
            }
        }
    }
    else
    {
        // 机身倾斜，拒绝开机
        beep_angle_thresdhold_sound();
        
        // 依然回复当前真实状态（0x00 关机），让显示板知道已收到指令并停止重发
        SendWifiData_Answer_Cmd(0x01, 0x00);
        tx_thread_sleep(2);
    }
}






#endif 

void rx_power_off_init_handler(void)
{
	
	 
	  if(gpro_t.g_power_flag ==true){
	 
         beep_key_click();
	    // 最新状态为 false，说明刚刚执行了“关机”翻转
        SendWifiData_Answer_Cmd(0x01,0);
	    tx_thread_sleep(2);//10ms *2 = 20ms.
	    gpro_t.g_power_flag = false;
		gon_t.off_step=0;
	    power_off_led_handler();
	    power_off_ctrl_handler();
      }
         
}


