#include "bsp.h"



/**
  * @brief  
  * @note  
  * @param: 
  *
**/
void plasma_set_status(bool idata) // 1-开启，0-关闭
{
       
 
	   if(idata==true){
	   	
      
		 LED_PLASMA_ON();
          
         if(cycle_timer_t.wr_rest_ten_minutes_flag  == false ) PLASMA_CTRL_ON() ;
		  
				
	  }
	  else{
	  	    
            LED_PLASMA_OFF();
      
            PLASMA_CTRL_OFF();
	 }


	  
   }


