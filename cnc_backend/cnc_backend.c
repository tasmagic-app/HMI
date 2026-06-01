/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 */

#include "config.h"
#include "cnc_backend.h"
#include "cnc_backend.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#define RX_BUF_SIZE  256
#define TX_BUF_SIZE  128

static char    _rx_buf[RX_BUF_SIZE];
static uint16_t _rx_pos = 0;

static cnc_machine_state_t _state;
static fw_type_t           _fw = FW_UNKNOWN;
static uint32_t            _poll_timer = 0;

/* ── UART ─────────────────────────────────────────────────────── */

static void _tx_byte(uint8_t b) { uart_putc_raw(CNC_UART_ID, (char)b); }
static void _tx_str (const char *s) { uart_puts(CNC_UART_ID, s); }

/* ── Firmware detection ───────────────────────────────────────── */

static void _detect(const char *line) {
    if (_fw != FW_UNKNOWN) return;
    if (strstr(line, "Grbl"))    { _fw = FW_GRBL;    return; }
    if (strstr(line, "FluidNC")) { _fw = FW_FLUIDNC; return; }
    if (line[0] == '{')          { _fw = FW_FLUIDNC; return; }
}

/* ── GRBL status parser ───────────────────────────────────────── */
/*
 * Full GRBL 1.1 format:
 * <State|WPos:x,y,z|Bf:bf,bc|Ln:n|FS:f,s|WCO:x,y,z|Ov:fo,ro,so|A:flags|Pn:flags>
 */
bool cnc_parse_grbl_status(const char *line, cnc_machine_state_t *out) {
    if (!line || line[0] != '<') return false;

    char buf[160];
    strncpy(buf, line + 1, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *end = strchr(buf, '>');
    if (end) *end = '\0';

    char *tok = strtok(buf, "|");
    if (!tok) return false;

    /* State — may have :N alarm sub-code e.g. "Alarm:1" */
    if      (strncmp(tok,"Idle",4)==0)  out->state=CNC_STATE_IDLE;
    else if (strncmp(tok,"Run",3)==0)   out->state=CNC_STATE_RUN;
    else if (strncmp(tok,"Hold",4)==0)  out->state=CNC_STATE_HOLD;
    else if (strncmp(tok,"Jog",3)==0)   out->state=CNC_STATE_JOG;
    else if (strncmp(tok,"Alarm",5)==0) {
        out->state=CNC_STATE_ALARM;
        char *sub=strchr(tok,':');
        if(sub) out->alarm_code=(uint8_t)atoi(sub+1);
    }
    else if (strncmp(tok,"Door",4)==0)  out->state=CNC_STATE_DOOR;
    else if (strncmp(tok,"Check",5)==0) out->state=CNC_STATE_CHECK;
    else if (strncmp(tok,"Home",4)==0)  out->state=CNC_STATE_HOME;
    else if (strncmp(tok,"Sleep",5)==0) out->state=CNC_STATE_SLEEP;
    else                                out->state=CNC_STATE_UNKNOWN;

    while ((tok = strtok(NULL, "|")) != NULL) {
        if (strncmp(tok,"WPos:",5)==0) {
            sscanf(tok+5,"%f,%f,%f",&out->wpos_x,&out->wpos_y,&out->wpos_z);
        }
        else if (strncmp(tok,"MPos:",5)==0) {
            sscanf(tok+5,"%f,%f,%f",&out->mpos_x,&out->mpos_y,&out->mpos_z);
            /* Derive WPos from MPos + WCO */
            out->wpos_x = out->mpos_x - out->wco_x;
            out->wpos_y = out->mpos_y - out->wco_y;
            out->wpos_z = out->mpos_z - out->wco_z;
        }
        else if (strncmp(tok,"WCO:",4)==0) {
            sscanf(tok+4,"%f,%f,%f",&out->wco_x,&out->wco_y,&out->wco_z);
        }
        else if (strncmp(tok,"FS:",3)==0) {
            uint16_t s=0;
            sscanf(tok+3,"%f,%hu",&out->feed_rate,&s);
            out->spindle_rpm = s;
            out->laser_power = s;
        }
        else if (strncmp(tok,"F:",2)==0) {
            sscanf(tok+2,"%f",&out->feed_rate);
        }
        else if (strncmp(tok,"Ov:",3)==0) {
            unsigned int fo=100,ro=100,so=100;
            sscanf(tok+3,"%u,%u,%u",&fo,&ro,&so);
            out->ov_feed    = (uint8_t)fo;
            out->ov_rapid   = (uint8_t)ro;
            out->ov_spindle = (uint8_t)so;
        }
        else if (strncmp(tok,"Bf:",3)==0) {
            unsigned int pln=0,rx=0;
            sscanf(tok+3,"%u,%u",&pln,&rx);
            out->planner_avail = (uint8_t)pln;
            out->rx_avail      = (uint8_t)rx;
        }
        else if (strncmp(tok,"A:",2)==0) {
            const char *a=tok+2;
            out->spindle_on    = (strchr(a,'S')!=NULL);
            out->spindle_ccw   = (strchr(a,'C')!=NULL && !out->spindle_on);
            out->coolant_flood = (strchr(a,'F')!=NULL);
            out->coolant_mist  = (strchr(a,'M')!=NULL);
        }
        else if (strncmp(tok,"Pn:",3)==0) {
            out->probe_triggered=(strchr(tok+3,'P')!=NULL);
        }
        else if (strncmp(tok,"Ln:",3)==0) {
            /* line number — ignore for now */
        }
    }

    out->last_update_ms = to_ms_since_boot(get_absolute_time());
    strncpy(out->raw_status, line, sizeof(out->raw_status)-1);
    return true;
}

/* ── FluidNC JSON parser ──────────────────────────────────────── */

static float _jf(const char *j, const char *k) {
    char s[36]; snprintf(s,sizeof(s),"\"%s\":",k);
    const char *p=strstr(j,s); if(!p) return 0.0f;
    p+=strlen(s); while(*p==' ')p++;
    return strtof(p,NULL);
}
static int _ji(const char *j, const char *k) {
    char s[36]; snprintf(s,sizeof(s),"\"%s\":",k);
    const char *p=strstr(j,s); if(!p) return 0;
    p+=strlen(s); while(*p==' ')p++;
    return (int)strtol(p,NULL,10);
}
static bool _jseq(const char *j, const char *k, const char *v) {
    char s[64]; snprintf(s,sizeof(s),"\"%s\":\"%s\"",k,v);
    return strstr(j,s)!=NULL;
}

bool cnc_parse_fluidnc_json(const char *line, cnc_machine_state_t *out) {
    if (!line || line[0]!='{') return false;
    if (!strstr(line,"\"status\"")) return false;

    if      (_jseq(line,"state","Idle"))  out->state=CNC_STATE_IDLE;
    else if (_jseq(line,"state","Run"))   out->state=CNC_STATE_RUN;
    else if (_jseq(line,"state","Hold"))  out->state=CNC_STATE_HOLD;
    else if (_jseq(line,"state","Alarm")) out->state=CNC_STATE_ALARM;
    else if (_jseq(line,"state","Home"))  out->state=CNC_STATE_HOME;
    else if (_jseq(line,"state","Jog"))   out->state=CNC_STATE_JOG;
    else                                   out->state=CNC_STATE_UNKNOWN;

    out->mpos_x=_jf(line,"x"); out->mpos_y=_jf(line,"y"); out->mpos_z=_jf(line,"z");
    out->wpos_x=out->mpos_x-out->wco_x;
    out->wpos_y=out->mpos_y-out->wco_y;
    out->wpos_z=out->mpos_z-out->wco_z;
    out->feed_rate    =_jf(line,"feed");
    uint16_t sp=(uint16_t)_ji(line,"spindle");
    out->spindle_rpm  =sp;
    out->laser_power  =sp;
    out->spindle_on   =(sp>0);
    out->ov_feed      =(uint8_t)_ji(line,"fo");  if(!out->ov_feed) out->ov_feed=100;
    out->ov_spindle   =(uint8_t)_ji(line,"so");  if(!out->ov_spindle) out->ov_spindle=100;
    out->last_update_ms=to_ms_since_boot(get_absolute_time());
    strncpy(out->raw_status,line,sizeof(out->raw_status)-1);
    return true;
}

/* ── Init ─────────────────────────────────────────────────────── */

void cnc_init(void) {
    memset(&_state,0,sizeof(_state));
    _state.state       = CNC_STATE_UNKNOWN;
    _state.ov_feed     = 100;
    _state.ov_rapid    = 100;
    _state.ov_spindle  = 100;

    uart_init(CNC_UART_ID, CNC_BAUD);
    gpio_set_function(CNC_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(CNC_UART_RX, GPIO_FUNC_UART);
    uart_set_hw_flow(CNC_UART_ID,false,false);
    uart_set_format(CNC_UART_ID,8,1,UART_PARITY_NONE);
    uart_set_fifo_enabled(CNC_UART_ID,true);

    sleep_ms(500);
    _tx_byte(0x18);     /* soft reset */
    sleep_ms(200);
    _tx_str("$I\n");    /* version probe */
}

/* ── Update loop ──────────────────────────────────────────────── */

void cnc_update(cnc_line_cb_t cb) {
    while (uart_is_readable(CNC_UART_ID)) {
        char c = uart_getc(CNC_UART_ID);
        if (c=='\r') continue;
        if (c=='\n' || _rx_pos>=RX_BUF_SIZE-1) {
            _rx_buf[_rx_pos]='\0';
            if (_rx_pos>0) {
                _detect(_rx_buf);
                if (_rx_buf[0]=='<') {
                    if(_fw==FW_FLUIDNC) cnc_parse_fluidnc_json(_rx_buf,&_state);
                    else                cnc_parse_grbl_status(_rx_buf,&_state);
                } else if(_rx_buf[0]=='{') {
                    cnc_parse_fluidnc_json(_rx_buf,&_state);
                } else if(strncmp(_rx_buf,"ALARM:",6)==0) {
                    _state.state=CNC_STATE_ALARM;
                    _state.alarm_code=(uint8_t)atoi(_rx_buf+6);
                }
                if(cb) cb(_rx_buf);
            }
            _rx_pos=0;
        } else {
            _rx_buf[_rx_pos++]=c;
        }
    }
    uint32_t now=to_ms_since_boot(get_absolute_time());
    if(now-_poll_timer>=CNC_POLL_MS){
        _poll_timer=now;
        cnc_request_status();
    }
}

/* ── Core commands ────────────────────────────────────────────── */

hmi_err_t cnc_send(const char *cmd) {
    if(!cmd) return HMI_ERR_INVALID;
    _tx_str(cmd); _tx_byte('\n');
    return HMI_OK;
}

hmi_err_t cnc_sendf(const char *fmt,...) {
    char buf[TX_BUF_SIZE];
    va_list ap; va_start(ap,fmt);
    vsnprintf(buf,sizeof(buf),fmt,ap);
    va_end(ap);
    return cnc_send(buf);
}

void cnc_request_status(void) { _tx_byte('?'); }

void cnc_get_state(cnc_machine_state_t *out) { if(out)*out=_state; }
fw_type_t cnc_get_fw_type(void) { return _fw; }

const char *cnc_state_str(cnc_state_t s) {
    switch(s){
        case CNC_STATE_IDLE:  return "IDLE";
        case CNC_STATE_RUN:   return "RUN";
        case CNC_STATE_HOLD:  return "HOLD";
        case CNC_STATE_JOG:   return "JOG";
        case CNC_STATE_ALARM: return "ALARM";
        case CNC_STATE_DOOR:  return "DOOR";
        case CNC_STATE_CHECK: return "CHECK";
        case CNC_STATE_HOME:  return "HOME";
        case CNC_STATE_SLEEP: return "SLEEP";
        case CNC_STATE_ESTOP: return "E-STOP";
        default:              return "???";
    }
}

/* ── Motion ───────────────────────────────────────────────────── */

hmi_err_t cnc_home(void)           { return cnc_send("$H"); }
hmi_err_t cnc_home_axis(char ax)   { return cnc_sendf("$H%c",ax); }
hmi_err_t cnc_unlock(void)         { return cnc_send("$X"); }

hmi_err_t cnc_estop(void) {
    _tx_byte(0x18);
    _state.state=CNC_STATE_ESTOP;
    cnc_spindle_off();
    return HMI_OK;
}

hmi_err_t cnc_feed_hold(void)   { _tx_byte('!'); return HMI_OK; }
hmi_err_t cnc_cycle_start(void) { _tx_byte('~'); return HMI_OK; }
hmi_err_t cnc_jog_cancel(void)  { _tx_byte(0x85); return HMI_OK; }

hmi_err_t cnc_jog(char axis, float dist, float feed) {
    return cnc_sendf("$J=G91 G21 %c%.4f F%.1f", axis, (double)dist, (double)feed);
}

hmi_err_t cnc_jog_xy(float dx, float dy, float feed) {
    return cnc_sendf("$J=G91 G21 X%.4f Y%.4f F%.1f",
                     (double)dx, (double)dy, (double)feed);
}

hmi_err_t cnc_goto_wpos(float x, float y, float z, float feed) {
    return cnc_sendf("G90 G21 G0 X%.4f Y%.4f Z%.4f F%.1f",
                     (double)x,(double)y,(double)z,(double)feed);
}

hmi_err_t cnc_set_wpos_zero(void) {
    return cnc_send("G10 L20 P1 X0 Y0 Z0");
}

hmi_err_t cnc_set_wpos_axis_zero(char axis) {
    return cnc_sendf("G10 L20 P1 %c0", axis);
}

/* ── Work Coordinates ─────────────────────────────────────────── */

hmi_err_t cnc_select_wcs(uint8_t n) {
    if(n<1||n>6) return HMI_ERR_INVALID;
    /* G54=n1, G55=n2, ... G59=n6 */
    static const char *wcs[]={"G54","G55","G56","G57","G58","G59"};
    return cnc_send(wcs[n-1]);
}

hmi_err_t cnc_set_wcs_here(uint8_t n, char axis, float val) {
    if(n<1||n>6) return HMI_ERR_INVALID;
    return cnc_sendf("G10 L20 P%u %c%.4f", n, axis, (double)val);
}

/* ── Probing ──────────────────────────────────────────────────── */

hmi_err_t cnc_probe_z(float feed, float max_travel) {
    /* G38.2: probe toward workpiece, alarm on failure */
    return cnc_sendf("G38.2 Z%.4f F%.1f", (double)-max_travel, (double)feed);
}

hmi_err_t cnc_probe_cancel(void) { return cnc_jog_cancel(); }

/* ── Tool ─────────────────────────────────────────────────────── */

hmi_err_t cnc_tool_change(uint8_t n) {
    return cnc_sendf("M6 T%u", n);
}

hmi_err_t cnc_set_tool_length(float offset) {
    return cnc_sendf("G43.1 Z%.4f", (double)offset);
}

/* ── Spindle / Laser ──────────────────────────────────────────── */

hmi_err_t cnc_spindle_on(uint16_t rpm) {
    if(rpm>SPINDLE_MAX_RPM) rpm=SPINDLE_MAX_RPM;
    return cnc_sendf("M3 S%u",rpm);
}

hmi_err_t cnc_spindle_on_ccw(uint16_t rpm) {
    if(rpm>SPINDLE_MAX_RPM) rpm=SPINDLE_MAX_RPM;
    return cnc_sendf("M4 S%u",rpm);
}

hmi_err_t cnc_spindle_off(void)    { return cnc_send("M5"); }

hmi_err_t cnc_laser_on(uint16_t pw, bool dynamic) {
    if(pw==0) return cnc_laser_off();
    if(pw>LASER_MAX_POWER) pw=LASER_MAX_POWER;
    return cnc_sendf("%s S%u", dynamic?"M4":"M3", pw);
}

hmi_err_t cnc_laser_off(void)      { return cnc_send("M5"); }

/* ── Coolant ──────────────────────────────────────────────────── */

hmi_err_t cnc_coolant_flood_on(void) { return cnc_send("M8"); }
hmi_err_t cnc_coolant_mist_on(void)  { return cnc_send("M7"); }
hmi_err_t cnc_coolant_off(void)      { return cnc_send("M9"); }

/* ── Realtime overrides ───────────────────────────────────────── */

void cnc_override_feed_reset(void)      { _tx_byte(0x90); }
void cnc_override_feed_plus10(void)     { _tx_byte(0x91); }
void cnc_override_feed_minus10(void)    { _tx_byte(0x92); }
void cnc_override_feed_plus1(void)      { _tx_byte(0x93); }
void cnc_override_feed_minus1(void)     { _tx_byte(0x94); }
void cnc_override_rapid_reset(void)     { _tx_byte(0x95); }
void cnc_override_rapid_half(void)      { _tx_byte(0x96); }
void cnc_override_rapid_quarter(void)   { _tx_byte(0x97); }
void cnc_override_spindle_reset(void)   { _tx_byte(0x99); }
void cnc_override_spindle_plus10(void)  { _tx_byte(0x9A); }
void cnc_override_spindle_minus10(void) { _tx_byte(0x9B); }
