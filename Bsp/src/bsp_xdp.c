#include "bsp.h"


// 为协议中的魔术字节定义常量，提高可读性
#define FRAME_HEADER        0xA5        //receive display board header  
#define FRAME_NUM           0x02          //main deviece number is 0x10 
#define FRAME_OLD_NUM       0x01          //older version device NUM
#define FRAME_ACK_NUM       0x80          //new version from main answer singnal 0x80 new version . 
#define FRAME_END_BYTE              0xFE
#define DATA_FRAME_TYPE_INDICATOR   0x0F
#define FRAME_COPY_NUM              0xFF   //this is older version .

#define ACK_SUCCESS 0x00U
#define ACK_FAILURE 0x01U




volatile uint8_t uart1_rx_buf[UART1_RX_BUF_SIZE];
volatile uint16_t uart1_rx_head ;
volatile uint16_t uart1_rx_tail ;

uint8_t fan_rx_stop_flag;



typedef void (*Usart1RxCallback)(uint8_t data);

static Usart1RxCallback usart1_rx_cb = NULL;  //定义一个全局静态函数指针

//static void usart1_invoke_callback(uint8_t data);


//static void usart1_isr_callback_handler(uint8_t data);
//static void parse_recieve_copy_data(uint8_t *pddata);


uint8_t rx_inputBuf[12];
uint8_t check_bcc_code;
uint8_t rx1_data;
uint8_t counter_power_flag;
uint8_t ptc_onoff_default ;


//提供注册接口
void usart1_register_rx_callback(Usart1RxCallback cb)
{
   usart1_rx_cb = cb;

}

void usart1_invoke_callback(uint8_t data)
{
   if(usart1_rx_cb !=NULL){

       usart1_rx_cb(data);
   }


}


void callback_register_usart1_rx(void)
{

   usart1_register_rx_callback(usart1_isr_callback_handler);

}

volatile uint8_t rx_state;

typedef struct Msg
{
    
	uint8_t   cmd_notice;
	uint8_t   execuite_cmd_notice;
	uint8_t   copy_cmd_flag;
	uint8_t   rx_data_flag;	
    uint8_t   bcc_check_code;
	uint8_t   check_code_hex;
    uint8_t   receive_data_length;
    uint8_t   data_length;
	uint8_t   rc_data_length;
	uint8_t   total_data_length;
    uint8_t   rx_end_code;
	uint8_t   rx_total_numbers;
	uint8_t   rx_data[4];
	uint8_t   usData[12];


}MSG_T;

MSG_T   gl_tMsg; 

uint8_t inputBuf[1];



//static void usart1_protocol_state_machine(uint8_t *pdata);

volatile uint8_t rx_usart1_data_counter=0;

uint8_t parse_exit_flag,parse_decoder_flag;
/****************************************************************************
	**
	*Function Name:void usart1_isr_callback_handler(void)
	*Function :  this is receive data from mainboard.
	*Input Ref:NO
	*Return Ref:NO
	*
*******************************************************************************/
#if 1
void usart1_isr_callback_handler(uint8_t data)
{
   
	switch(rx_state){

	 case 0:
		if(data == FRAME_HEADER){
			rx_usart1_data_counter=0;
			gl_tMsg.usData[rx_usart1_data_counter]=data;
			
			rx_state =1;

		}
		else{
		   rx_state =0;

		}
	 break;

	 case 1:
			rx_usart1_data_counter++;
			gl_tMsg.usData[rx_usart1_data_counter]=data;

	        if(gl_tMsg.usData[rx_usart1_data_counter]==0x01 || gl_tMsg.usData[rx_usart1_data_counter]==0x02){
			 
				 rx_state = 2;
			 }
			 else{
				rx_state = 0;
				
             }

	 break;

	 case 2:
	 
		   rx_usart1_data_counter++;
           gl_tMsg.usData[rx_usart1_data_counter]=data;
		   
		  if(gl_tMsg.usData[rx_usart1_data_counter]==0xFE && rx_usart1_data_counter> 4){
		      rx_state = 3;
		  }
		 
     break;
			 
	 case 3:
		       rx_usart1_data_counter++;
	           gl_tMsg.usData[rx_usart1_data_counter]=data;
			 
	           rx_state = 0;
               gl_tMsg.rx_total_numbers = rx_usart1_data_counter;

			   gl_tMsg.rx_end_code = 0;
			   
		       //gpro_t.decoder_success_flag=1;

			   gl_tMsg.bcc_check_code = data;

               wifi_semaphore_xtask();//display_board_xtask_notice();

	 break;

	 default:
	   rx_state =0;

	 break;

	 }

}
#else 
UartRxFrame_t rx_frame;

void usart1_isr_callback_handler(uint8_t data)
{
    static uint8_t rx_state = 0;
   // static UartRxFrame_t rx_frame;

    switch (rx_state)
    {
        case 0:
            if (data == FRAME_HEADER) {
                rx_frame.len = 0;
                rx_frame.data[rx_frame.len] = data;
			    rx_state = 1;
            }
            break;

        case 1:
			rx_frame.len++;
            /* 防止异常干扰导致数组越界 */
            if (rx_frame.len >= FRAME_MAX_LEN) {
                rx_state = 0;
                break;
            }
            rx_frame.data[rx_frame.len] = data;

            if (data == FRAME_COPY_NUM && rx_frame.len == 2){ // 对应原 tx_counter_nums == 2
                rx_state = 3;
            } else if (data == FRAME_END_BYTE && rx_frame.len > 4){ // 对应原 tx_counter_nums > 4
                rx_state = 2;
            }
            break;

        case 2: // 接收普通帧的最后一个字节（BCC校验码）
            rx_frame.len ++;
            if (rx_frame.len < FRAME_MAX_LEN) {
                rx_frame.data[rx_frame.len] = data; // 存入 BCC
                rx_frame.is_copy_cmd = 0;
                /* 中断中必须使用 TX_NO_WAIT，队列满则丢弃当前帧，绝不阻塞 */
                tx_queue_send(&g_usart1_rx_queue, &rx_frame, TX_NO_WAIT);
            }
            rx_state = 0;
            break;

        case 3: // copy cmd
            rx_frame.len ++;
            if (rx_frame.len >= FRAME_MAX_LEN) {
                rx_state = 0;
                break;
            }
            rx_frame.data[rx_frame.len] = data;

            if (data == FRAME_END_BYTE && rx_frame.len > 4) {
                rx_state = 4;
            }
            break;

        case 4: // 接收 copy cmd 的最后一个字节（BCC校验码）
            rx_frame.len ++;
            if (rx_frame.len < FRAME_MAX_LEN) {
                rx_frame.data[rx_frame.len] = data; // 存入 BCC
                rx_frame.is_copy_cmd = 1;
                tx_queue_send(&g_usart1_rx_queue, &rx_frame, TX_NO_WAIT);
            }
            rx_state = 0;
            break;

        default:
            rx_state = 0;
            break;
    }
}
#endif 



#if 1
/********************************************************************************
	**
	*Function Name:void usart1_protocol_state_machine(void)
	*Function :  in process bsp_freertos.c xTaskMsgPro
	*Input Ref:NO
	*Return Ref:NO
	*
*******************************************************************************/
void usart1_protocol_state_machine(uint8_t *pdata)
{

   static uint8_t ptc_set_wifi = 0xff;
   switch(pdata[2]){

   case 0:

   break;

   case 0x01: //power turn on or off

        if(pdata[3] == 0x01){ //open
          gpro_t.g_out_display_flag = true;      
		  rx_power_on_init_handler();    
		         
				
	    }
        else if(pdata[3] == 0x0){ //close 
		  gpro_t.g_out_display_flag = true;  

		  rx_power_off_init_handler()	;
             
		}
      
      break;

	  case 0x02: //PTC turn on or off 
          
      
       if(pdata[3] == 0x01 ){//phone_cmd_power

	     beep_key_click();
	     SendWifiData_Answer_Cmd(0x02,0x01); //
          tx_thread_sleep(2); 
		
       }
       else if(pdata[3]== 0){
	   
		  beep_key_click();
	      SendWifiData_Answer_Cmd(0x02,0x0); //
          tx_thread_sleep(2); 
     
       }
    
      break;

	  
     case 0x03: //PLASMA ACTIVE OPEN OR CLOSE
   
		  if(pdata[3]== 0x01){
			 
			 beep_key_click();
			 gpro_t.g_plasma_flag = 1;//plasma_open_f = 1;
			 
			 if(cycle_timer_t.wr_rest_ten_minutes_flag == false && gpro_t.fan_warning_f == false){
			 	LED_PLASMA_ON();
				PLASMA_CTRL_ON(); 
   
			 }
			 SendWifiData_Answer_Cmd(0x03,0x01); //
			tx_thread_sleep(2); 
			 
		  }
		  else if(pdata[3]  == 0x0){
			 beep_key_click();
			
			 gpro_t.g_plasma_flag = false;
		     LED_PLASMA_OFF();
			 PLASMA_CTRL_OFF();
			 

			SendWifiData_Answer_Cmd(0x03,0x0); //
			tx_thread_sleep(2); 
			  
		  
		  }
   
   
	break;

	   
   	case 0x04: //ultrasonic	ACTIVE OPEN OR CLOSE
          	 
    if(pdata[3]  == 0x01){  //open 
			 beep_key_click();
			
   
			if(cycle_timer_t.wr_rest_ten_minutes_flag ==0){
				
   
			}
			
			SendWifiData_Answer_Cmd(0x04,0x01); //
			//tx_thread_sleep(2); 
   
		  }
		  else if(pdata[3] == 0x0){ //close 
              beep_key_click();
		
			
			
			SendWifiData_Answer_Cmd(0x04,0x0); //
			tx_thread_sleep(2); 
   
		  }
   
      
    break;

	
     case  0x05: // link wifi command
       if(pdata[3] == 0x01){  // link wifi 
        
          beep_key_click();
         
	      gpro_t.wifi_connected_success_flag=0;
          gpro_t.link_net_flag =1;
		 
         
		
          SendWifiData_Answer_Cmd(0x05,0x01); //WT.EDIT 2024.12.28
          //tx_thread_sleep(2);
         
      
        }

     break;

	  case 0x06: //buzzer sound command 
         if(pdata[3] == 0x01)beep_key_click();
		 
     break;

	 case 0x07://AI comm turn on or turn off

      if(pdata[3]== 0x01 || pdata[3]==0x02){
	  	 beep_key_click();
         gpro_t.g_ai_flag = 1;
	     ai_set_status(gpro_t.g_ai_flag);
		 
	     
	  }
	  else if(pdata[3]== 0){
	  	  beep_key_click();
          gpro_t.g_ai_flag = 0; 
	      ai_set_status(gpro_t.g_ai_flag);
		  

	  }

	break;

    case 0x0E:  //制冷片--打开或者关闭

	   if(gpro_t.water_pos_warning_flag== false){
		   if(pdata[3]== 0x01){
			   beep_key_click();
			   SendWifiData_Answer_Cmd(0x0E,0x01); //
	           tx_thread_sleep(2);
			   gpro_t.tec_control_flag = true;
			   if(cycle_timer_t.wr_rest_ten_minutes_flag == false && gpro_t.fan_warning_f == false){
			   	 TEC_CTRL_ON();
			   }
			  
			}
			else if(pdata[3]== 0){
				beep_key_click();
				SendWifiData_Answer_Cmd(0x0E,0); //
	            tx_thread_sleep(2);
				gpro_t.tec_control_flag = false ;
				TEC_CTRL_OFF();
		
			}
	   	}
	  
    break;

	

	 case 0x10: //power on or off don't sound .
	 
        

    
	 break;

      case 0x11://第二个外接显示板通知指令
		    gpro_t.g_out_display_flag = pdata[3];
	  break; 
	  
	  case 0x16 : //buzzer sound command with answer .

        beep_key_click();
        
         SendWifiData_Answer_Cmd(0x16,0x01); //WT.EDIT 2025.07.28
	     //tx_thread_sleep(2); 

	  break;

	  case 0x1E: //风扇速度大小,指令
	  
	    if(pdata[4]==1){
			beep_key_click();
		    gpro_t.g_fan_speed = pdata[5]; 
		    fan_speed_adjust_handler(gpro_t.g_fan_speed);

		}

	  break;

	  
	  //begin 0x2x
      case 0x27: //AI command without buzzer sound
	  case 0x17: //AI notice
	  
	  if(pdata[3] == 0x02){
	 
		
           gpro_t.g_ai_flag = 0;//AI_led_open_f =0;
           if(gpro_t.wifi_connected_success_flag ==1){
	          MqttData_Publish_AitState(2);
			   
	       }
       }
       else if(pdata[3] == 0x01){ //AI mode 
       
	     gpro_t.g_ai_flag=1;

         if(gpro_t.wifi_connected_success_flag ==1){
	         MqttData_Publish_AitState(1);
			
	      }
		 
       }


	 break;


	  case 0x19: //works 2 hours ,then have a rest 10 minutes ->notice 
       
	  break;

  
	case 0x1C: // is time data: hours,minutes,sencodes.
		   
	break;


	case 0x22: //PTC ON OR OFF by compare temperature value .
       
    break;


	 
	 case 0x2A: //smart phone or display  board set temperature .receive.
	    
	 break;

	 

	 case 0x6C: //Synchronize local time ->two display board 

	   if(pdata[4]==0x03){ 

		     if(pdata[5] < 24 && pdata[6] < 61 && pdata[7] < 61){
         
		      //gpro_t.disp_works_hours= pdata[5];
			 
			  //gpro_t.disp_works_minutes =pdata[6];
			

			  ///gpro_t.gTimer_works_time_seconds=pdata[7];
			
		     }
		 }

	 break;

	 case 0xF0: //software version difference older and new sotfware 
      
            soft_version = pdata[3];
	 
		   #if DEBUG_ENABLE


               printf("soft_version = %d \r\n",soft_version);
		   

		   #endif 

    break;


	case 0xFF: //copy comand or notice or data.

	       parse_recieve_copy_data(pdata) ;

	break;

	}

}
 
#endif 

#if 1
/**********************************************************************
	*
	*Function Name:static void parse_recieve_copy_data_handler(void)
	*Function: display board send to mainboard answer signal
	*Input Ref:NO
	*Return Ref:NO
	*
**********************************************************************/
void parse_recieve_copy_data(uint8_t *pddata)
{

    switch(pddata[3]){
    
       case 0:
    
    
       break;

	   case 0x01:

	     if(pddata[4] == 0x01){ //open

	        gpro_t.g_out_display_flag= true;

		 }
        else if(pddata[4] == 0x0){ //close 

		   gpro_t.g_out_display_flag= true;
		 }
	   

	   break;

	   case 0x11:
	   	
	     if(pddata[4] == 0x01) gpro_t.g_out_display_flag =1;

	   break;

	   
    }
      
 }

#endif 
/**
  * @brief This function handles USART1 global interrupt 
  * @param
  * @retrval 
**/
#if 1
void decoder_handler(void)
{
   // gpro_t.decoder_success_flag=0;
	check_bcc_code = bcc_check(gl_tMsg.usData,gl_tMsg.rx_total_numbers);
	if(check_bcc_code == gl_tMsg.bcc_check_code){
		usart1_protocol_state_machine(gl_tMsg.usData);
    }
}
#endif 

#if 0
/****************************************************************************
	**
	*Function Name: 查表法解析数据
	*Function :  
	*Input Ref:NO
	*Return Ref:NO
	*
*******************************************************************************/
/* 1. 定义协议处理函数指针类型 */
typedef void (*cmd_exec_fn)(const uint8_t *pdata);

/* 2. 路由表项结构体 */
typedef struct {
    uint8_t     cmd;       // 命令字 pdata[2]
    cmd_exec_fn handler;   // 专属业务处理函数
    bool        auto_beep; // 是否自动触发按键蜂鸣器
    bool        auto_ack;  // 是否自动回复 SendWifiData_Answer_Cmd(cmd, pdata[3])
} cmd_route_item_t;

/* 统一带帧间隔的应答辅助函数（后续主板改用队列后可去掉 sleep） */
static void send_answer_with_delay(uint8_t cmd, uint8_t param)
{
    SendWifiData_Answer_Cmd(cmd, param);
    tx_thread_sleep(2U);
}

/* ==================== 3. 各指令独立业务处理函数 ==================== */

// 0x01: 开关机
static void handle_cmd_01_power(const uint8_t *pdata)
{
    if (pdata[3] == 0x01U) {
        gpro_t.g_out_display_flag = true;
        rx_power_on_init_handler();
    } else if (pdata[3] == 0x00U) {
        gpro_t.g_out_display_flag = true;
        rx_power_off_init_handler(); // 修复了原代码缺少分号的问题
    }
}

// 0x02: PTC 开关（仅需蜂鸣+应答，由路由表自动完成，无额外业务可设为 NULL）
static void handle_cmd_02_ptc(const uint8_t *pdata)
{



}

// 0x03: 等离子开关
static void handle_cmd_03_plasma(const uint8_t *pdata)
{
    if (pdata[3] == 0x01U) {
        gpro_t.g_plasma_flag = 1;
        if ((cycle_timer_t.wr_rest_ten_minutes_flag == false) && (gpro_t.fan_warning_f == false)) {
            PLASMA_CTRL_ON(); // 修复了原代码多余的 {{ 括号
        }
    } else if (pdata[3] == 0x00U) {
        gpro_t.g_plasma_flag = false;
        PLASMA_CTRL_OFF();
    }
}

// 0x04: 超声波开关
static void handle_cmd_04_ultrasonic(const uint8_t *pdata)
{
    if (pdata[3] == 0x01U) {
        if (cycle_timer_t.wr_rest_ten_minutes_flag == 0) {
            // 预留开启逻辑
        }
    }
	else{


	}
}

// 0x05: Wi-Fi 配网指令（仅 pdata[3] == 0x01 时响应，保持原逻辑独立处理）
static void handle_cmd_05_link_wifi(const uint8_t *pdata)
{
    if (pdata[3] == 0x01U) {
        beep_key_click();
        gpro_t.wifi_connected_success_flag = 0;
        gpro_t.link_net_flag               = 1;
        send_answer_with_delay(0x05U, 0x01U);
    }
}

// 0x06: 仅蜂鸣器提示
static void handle_cmd_06_buzzer(const uint8_t *pdata)
{
    if (pdata[3] == 0x01U) {
        beep_key_click();
    }
}

// 0x07: AI 模式开关（带蜂鸣）
static void handle_cmd_07_ai_ctrl(const uint8_t *pdata)
{
    if ((pdata[3] == 0x01U) || (pdata[3] == 0x02U)) {
        beep_key_click();
        gpro_t.g_ai_flag = 1;
        ai_set_status(gpro_t.g_ai_flag);
    } else if (pdata[3] == 0x00U) {
        beep_key_click();
        gpro_t.g_ai_flag = 0;
        ai_set_status(gpro_t.g_ai_flag);
    }
}

// 0x0E: 制冷片 TEC 开关（受水位报警限制，因此内部自行控制蜂鸣与应答）
static void handle_cmd_0e_tec(const uint8_t *pdata)
{
    if (gpro_t.water_pos_warning_flag == false) {
        if (pdata[3] == 0x01U) {
            beep_key_click();
            send_answer_with_delay(0x0EU, 0x01U);
            gpro_t.tec_control_flag = true;
            if ((cycle_timer_t.wr_rest_ten_minutes_flag == false) && (gpro_t.fan_warning_f == false)) {
                TEC_CTRL_ON();
            }
        } else if (pdata[3] == 0x00U) {
            beep_key_click();
            send_answer_with_delay(0x0EU, 0x00U);
            gpro_t.tec_control_flag = false;
            TEC_CTRL_OFF();
        }
    }
}

// 0x11: 外接显示板通知
static void handle_cmd_11_ext_disp(const uint8_t *pdata)
{
    gpro_t.g_out_display_flag = pdata[3];
}

// 0x16: 蜂鸣并固定应答 0x01
static void handle_cmd_16_buzzer_ack(const uint8_t *pdata)
{
    (void)pdata;
    beep_key_click();
    send_answer_with_delay(0x16U, 0x01U);
}

// 0x1E: 风速调节
static void handle_cmd_1e_fan_speed(const uint8_t *pdata)
{
    if (pdata[4] == 1U) {
        beep_key_click();
        gpro_t.g_fan_speed = pdata[5];
    }
}

// 0x17 & 0x27: AI 状态同步（无蜂鸣，同步 MQTT）
static void handle_cmd_ai_notice(const uint8_t *pdata)
{
    if (pdata[3] == 0x02U) {
        gpro_t.g_ai_flag = 0;
        if (gpro_t.wifi_connected_success_flag == 1) {
            MqttData_Publish_AitState(2);
        }
    } else if (pdata[3] == 0x01U) {
        gpro_t.g_ai_flag = 1;
        if (gpro_t.wifi_connected_success_flag == 1) {
            MqttData_Publish_AitState(1);
        }
    }
}

// 0x6C: 同步本地时间
static void handle_cmd_6c_sync_time(const uint8_t *pdata)
{
    if (pdata[4] == 0x03U) {
        if ((pdata[5] < 24U) && (pdata[6] < 61U) && (pdata[7] < 61U)) {
            // gpro_t.disp_works_hours      = pdata[5];
            // gpro_t.disp_works_minutes    = pdata[6];
            // gpro_t.gTimer_works_time_seconds = pdata[7];
        }
    }
}

// 0xF0: 软件版本读取
static void handle_cmd_f0_version(const uint8_t *pdata)
{
    soft_version = pdata[3];
#if DEBUG_ENABLE
    printf("soft_version = %d \r\n", soft_version);
#endif
}

// 0xFF: 转发拷贝数据解析
//static void handle_cmd_ff_copy_data(const uint8_t *pdata)
//{
  //  parse_recieve_copy_data((uint8_t *)pdata);
//}

/* ==================== 4. 紧凑指令路由表（存入 Flash） ==================== */
static const cmd_route_item_t k_protocol_routes[] = {
    /* cmd,   handler,                  auto_beep, auto_ack */
    { 0x01U, handle_cmd_01_power,       false,     false }, // 开关机
    { 0x02U, NULL,                      true,      true  }, // PTC 开关（仅蜂鸣+回传）
    { 0x03U, handle_cmd_03_plasma,      true,      true  }, // 等离子开关
    { 0x04U, handle_cmd_04_ultrasonic,  true,      true  }, // 超声波开关
    { 0x05U, handle_cmd_05_link_wifi,   false,     false }, // Wi-Fi 配网
    { 0x06U, handle_cmd_06_buzzer,      false,     false }, // 蜂鸣器指令
    { 0x07U, handle_cmd_07_ai_ctrl,     false,     false }, // AI 模式控制
    { 0x0EU, handle_cmd_0e_tec,         false,     false }, // 制冷片 TEC 控制
    { 0x11U, handle_cmd_11_ext_disp,    false,     false }, // 外接显示板通知
    { 0x16U, handle_cmd_16_buzzer_ack,  false,     false }, // 蜂鸣+固定应答0x01
    { 0x17U, handle_cmd_ai_notice,      false,     false }, // AI 通知（复用同一函数）
    { 0x1EU, handle_cmd_1e_fan_speed,   false,     false }, // 风扇速度
    { 0x27U, handle_cmd_ai_notice,      false,     false }, // AI 无声指令（复用同一函数）
    { 0x6CU, handle_cmd_6c_sync_time,   false,     false }, // 同步时间
    { 0xF0U, handle_cmd_f0_version,     false,     false }, // 软件版本

    /* 预留空指令(0x00, 0x10, 0x19, 0x1C, 0x22, 0x2A)未触发任何动作，无需占表，需要时直接加一行即可 */
};

/* ==================== 5. 协议分发主入口 ==================== */
void usart1_protocol_state_machine(uint8_t *pdata)
{
    if (pdata == NULL) {
        return;
    }

    const uint8_t cmd       = pdata[2];
    const uint8_t table_len = (uint8_t)(sizeof(k_protocol_routes) / sizeof(k_protocol_routes[0]));

    for (uint8_t i = 0U; i < table_len; i++) {
        if (k_protocol_routes[i].cmd == cmd) {
            // 1. 统一自动蜂鸣（仅当参数为 0x00 或 0x01 合法开关值时触发，防止非法参数误响）
            if (k_protocol_routes[i].auto_beep && (pdata[3] <= 0x01U)) {
                beep_key_click();
            }

            // 2. 执行专属业务处理函数
            if (k_protocol_routes[i].handler != NULL) {
                k_protocol_routes[i].handler(pdata);
            }

            // 3. 统一自动回传 ACK 应答
            if (k_protocol_routes[i].auto_ack && (pdata[3] <= 0x01U)) {
                send_answer_with_delay(cmd, pdata[3]);
            }
            return;
        }
    }
}

/****************************************************************************
	**
	*Function Name: 查表法解析数据 应答信号
	*Function :  
	*Input Ref:NO
	*Return Ref:NO
	*
******************************************************************************/

typedef void (*copy_cmd_handler_t)(const uint8_t *pddata);

typedef struct {
    uint8_t            cmd;
    copy_cmd_handler_t handler;
} copy_cmd_route_t;

//0x01 : 应答开机信号
static void handle_copy_cmd_01(const uint8_t *pddata)
{
    if (pddata[4] == 0x01U) {
        gpro_t.g_out_display_flag = true;
    } else if (pddata[4] == 0x00U) {
        /* 原代码这里在 pddata[4] == 0x00 时也写了 true，若需关机请改回 false */
        gpro_t.g_out_display_flag = true;
    }
}

//0x11: 外接显示板-通知
static void handle_copy_cmd_11(const uint8_t *pddata)
{
    if (pddata[4] == 0x01U) {
        gpro_t.g_out_display_flag = true;
    }
}

//声明一个 copy_cmd_route_t 类型数组s_copy_cmd_routes[]
static const copy_cmd_route_t s_copy_cmd_routes[] = {
    { 0x01U, handle_copy_cmd_01 },
    { 0x11U, handle_copy_cmd_11 },
    /* 0x00 原为空分支，暂不入表；后续需要时再补 handler */
};

void parse_recieve_copy_data(uint8_t *pddata)
{
    uint8_t cmd,i;
	

    if (pddata == NULL) {
        return;
    }

    cmd = pddata[3];
    for (i = 0; i < (sizeof(s_copy_cmd_routes) / sizeof(s_copy_cmd_routes[0])); i++) {
        if (s_copy_cmd_routes[i].cmd == cmd) {
            if (s_copy_cmd_routes[i].handler != NULL) {
                s_copy_cmd_routes[i].handler(pddata);
            }
            return;
        }
    }
}

#endif 

