#include <LPC17xx.h>
#include <stdio.h>

/* ================= DEFINES ================= */
#define RTC_PWR (1<<9)

/* LCD */
#define RS   (1<<10)
#define EN   (1<<11)
#define DATA (0xFF<<15)
#define VAL (0xFF << 15)

/* Switch */
#define SW9  (1<<11)   // P2.11 Active LOW

/* LEDs & Buzzer */
#define LED_MASK (0xFF<<19)
#define BUZZER   (1<<27)

/* LCDs */
#define ROW_PINS (0xF << 4) 
#define COL_PINS (0xF)

/* ================= GLOBALS ================= */
int alarm_h = 0, alarm_m = 0;
int alarm_active = 0;
int alarm_counter = 0;
int last_sec = -1;
int fast_toggle = 0;
int snooze_pending = 0;

/* ================= DELAY ================= */
void delay_ms(unsigned int ms)
{
    unsigned int i,j;
    for(i=0;i<ms;i++)
        for(j=0;j<6000;j++);
}

/* ================= LCD ================= */
void lcd_cmd(unsigned char cmd)
{
    LPC_GPIO0->FIOCLR = DATA;
    LPC_GPIO0->FIOSET = cmd << 15;
    LPC_GPIO0->FIOCLR = RS;
    LPC_GPIO0->FIOSET = EN;
    delay_ms(2);
    LPC_GPIO0->FIOCLR = EN;
}

void lcd_data(unsigned char d)
{
    LPC_GPIO0->FIOCLR = DATA;
    LPC_GPIO0->FIOSET = d << 15;
    LPC_GPIO0->FIOSET = RS;
    LPC_GPIO0->FIOSET = EN;
    delay_ms(2);
    LPC_GPIO0->FIOCLR = EN;
}

void lcd_init(void)
{
    LPC_GPIO0->FIODIR |= RS | EN | DATA;
    delay_ms(20);
    lcd_cmd(0x38);
    lcd_cmd(0x0C);
    lcd_cmd(0x06);
    lcd_cmd(0x01);
}

void lcd_str(char *s)
{
    while(*s) lcd_data(*s++);
}

void lcd_goto(char pos)
{
    lcd_cmd(0x80 + pos);
}

void lcd_dat_write(char dat)
{
 LPC_GPIO0->FIOCLR = VAL;  // VAL = 00000000b
 LPC_GPIO0->FIOSET = dat << 15; // val = cmd
 LPC_GPIO0->FIOSET = RS; // RS = 1;
 LPC_GPIO0->FIOSET = EN; // EN = 1;
 delay_ms(10);
 LPC_GPIO0->FIOCLR = EN; // EN = 0;
}

void lcd_cmd_write(char cmd)
{
 LPC_GPIO0->FIOCLR = VAL;  // VAL = 00000000b
 LPC_GPIO0->FIOSET = cmd << 15; // val = cmd
 LPC_GPIO0->FIOCLR = RS; // RS = 0;
 LPC_GPIO0->FIOSET = EN; // EN = 1;
 delay_ms(10);
 LPC_GPIO0->FIOCLR = EN; // EN = 0;
}
/* ================= KEYPAD ================= */
char keypad(void)
{
    const char keymap[4][4] = {
        {'0','1','2','3'}, 
        {'4','5','6','7'}, 
        {'8','9','A','B'}, 
        {'C','D','E','F'} 
    };

    int code[4] = {0x0E , 0x0D , 0x0B , 0x07};
    int i, j, val;

    LPC_GPIO2->FIODIR |= ROW_PINS;   // Rows output
    LPC_GPIO2->FIODIR &= ~COL_PINS;  // Columns input

    while(1)
    {
        for(i = 0; i < 4; i++)
        {
            LPC_GPIO2->FIOCLR = ROW_PINS;
            LPC_GPIO2->FIOSET = code[i] << 4;

            for(j = 0; j < 4; j++)
            {
                val = LPC_GPIO2->FIOPIN & 0x0F;
                if(val == code[j])
                {
                    delay_ms(20);   // debounce

                    /* wait for key release */
                    while((LPC_GPIO2->FIOPIN & 0x0F) == code[j]);

                    return keymap[i][j];  // ? RETURN KEY
                }
            }
        }
    }
}

/* ================= MAIN ================= */
int main(void)
{
    char buf[20];
    char digits[2];
    int index;
    char key;

    /* GPIO INIT */
    LPC_GPIO1->FIODIR |= LED_MASK | BUZZER;
    LPC_GPIO1->FIOCLR = LED_MASK | BUZZER;
    LPC_GPIO2->FIODIR &= ~SW9;

    lcd_init();
    lcd_str("Hello..!");
    delay_ms(800);
    lcd_cmd(0x01);

    /* RTC INIT */
    LPC_SC->PCONP |= RTC_PWR;
    LPC_RTC->CCR = 0;
    LPC_RTC->SEC = 0;
    LPC_RTC->MIN = 10;
    LPC_RTC->HOUR = 11;
    LPC_RTC->DOM = 23;
    LPC_RTC->MONTH = 12;
    LPC_RTC->YEAR = 2025;
    LPC_RTC->CCR = 1;

    /* ===== INITIAL SCREEN ===== */
    while(1)
    {
        sprintf(buf,"%02d/%02d/%02d %02d:%02d",
                LPC_RTC->DOM,
                LPC_RTC->MONTH,
                LPC_RTC->YEAR % 100,
                LPC_RTC->HOUR,
                LPC_RTC->MIN);

        lcd_goto(0); lcd_str(buf);
        lcd_goto(0x40); lcd_str("SET AL PRESS S9");

        if(!(LPC_GPIO2->FIOPIN & SW9))
        {
            delay_ms(200);
            while(!(LPC_GPIO2->FIOPIN & SW9));
            break;
        }
    }

    /* ===== SET ALARM HOUR ===== */
    lcd_cmd(0x01);
    lcd_str("ENTER AL HOUR");
    lcd_goto(0x40);
    index = 0;

    while(index < 2)
    {
        key = keypad();
        if(key >= '0' && key <= '9')
        {
            digits[index++] = key;
            lcd_data(key);
        }
    }
    alarm_h = (digits[0]-'0')*10 + (digits[1]-'0');

    while(!(LPC_GPIO2->FIOPIN & SW9));
    delay_ms(200);

    /* ===== SET ALARM MIN ===== */
    lcd_cmd(0x01);
    lcd_str("ENTER AL MIN");
    lcd_goto(0x40);
    index = 0;

    while(index < 2)
    {
        key = keypad();
        if(key >= '0' && key <= '9')
        {
            digits[index++] = key;
            lcd_data(key);
        }
    }
    alarm_m = (digits[0]-'0')*10 + (digits[1]-'0');

    while(!(LPC_GPIO2->FIOPIN & SW9));
    delay_ms(200);
    lcd_cmd(0x01);

    /* ===== RUNNING CLOCK ===== */
    while(1)
    {
        sprintf(buf,"%02d/%02d/%04d",
                LPC_RTC->DOM,
                LPC_RTC->MONTH,
                LPC_RTC->YEAR);
        lcd_goto(0); lcd_str(buf);

        sprintf(buf,"%02d:%02d:%02d A %02d:%02d",
                LPC_RTC->HOUR,
                LPC_RTC->MIN,
                LPC_RTC->SEC,
                alarm_h,
                alarm_m);
        lcd_goto(0x40); lcd_str(buf);

        /* ALARM TRIGGER */
        if(!alarm_active &&
           LPC_RTC->HOUR == alarm_h &&
           LPC_RTC->MIN  == alarm_m &&
           (LPC_RTC->SEC == 0 || snooze_pending))
        {
            alarm_active = 1;
            alarm_counter = 0;
            last_sec = -1;
            fast_toggle = 0;
            snooze_pending = 0;
        }

        /* ALARM ACTIVE */
        if(alarm_active)
        {
            if(LPC_RTC->SEC != last_sec)
            {
                last_sec = LPC_RTC->SEC;
                alarm_counter++;
            }

            fast_toggle ^= 1;
            if(fast_toggle)
                LPC_GPIO1->FIOSET = LED_MASK | BUZZER;
            else
                LPC_GPIO1->FIOCLR = LED_MASK | BUZZER;

            lcd_goto(0); 
			lcd_str("ALARM RINGING ");
            lcd_goto(0x40); 
			lcd_str("PRESS S9");

            /* SNOOZE */
            if(!(LPC_GPIO2->FIOPIN & SW9))
            {
                delay_ms(200);
                while(!(LPC_GPIO2->FIOPIN & SW9));

                alarm_m++;
                if(alarm_m >= 60)
                {
                    alarm_m = 0;
                    alarm_h = (alarm_h + 1) % 24;
                }

                snooze_pending = 1;
                alarm_active = 0;
                alarm_counter = 0;
                last_sec = -1;
                fast_toggle = 0;

                LPC_GPIO1->FIOCLR = LED_MASK | BUZZER;
                lcd_cmd(0x01);
                lcd_str("SNOOZE 1 MIN");
                delay_ms(1000);
                lcd_cmd(0x01);
            }

            /* AUTO STOP AFTER ~5s */
            if(alarm_counter >= 10)
            {
                LPC_GPIO1->FIOCLR = LED_MASK | BUZZER;
                alarm_active = 0;
                lcd_cmd(0x01);
            }
        }
    }
}
