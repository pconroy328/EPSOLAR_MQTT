/* EPSOLAR_MQTT - solar controller telemetry publisher */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <math.h>
#include <time.h>
#include <stdatomic.h>
#include <mosquitto.h>
#include "log4c.h"
#include "jsonMessageMaker.h"

static volatile sig_atomic_t stopping;
static int interval = 60, controllerID = 1, slave = 1, level = 3;
static int syncClock = 1, extraData, simulate, once, stdoutMode;
static const char *host = "localhost", *top = "SCC", *device;
static char dataTopic[1024], statusTopic[1024];
static struct mosquitto *mqtt;
static atomic_int mqttOnline;
static void onConnect(struct mosquitto *m, void *arg, int rc)
{ (void)m; (void)arg; atomic_store(&mqttOnline, rc == 0); }
static void onDisconnect(struct mosquitto *m, void *arg, int rc)
{ (void)m; (void)arg; (void)rc; atomic_store(&mqttOnline, 0); }


static void stopHandler(int sig) { (void)sig; stopping = 1; }
static long number(const char *s, long min, long max)
{
    char *end;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || end == s || *end || n < min || n > max) {
        fprintf(stderr, "Invalid numeric option: %s\n", s);
        exit(EXIT_FAILURE);
    }
    return n;
}
static void help(void)
{
    puts("-h HOST -t TOPIC -s SECONDS -i ID -p DEVICE -v LEVEL -c (no clock sync) -x (extra data)\n"
         "--slave ID --simulate --once --stdout --help");
}
static void parse(int argc, char **argv)
{
    static const struct option opts[] = {
        {"slave",1,0,1000},{"simulate",0,0,1001},{"once",0,0,1002},
        {"stdout",0,0,1003},{"help",0,0,1004},{0,0,0,0}};
    int c;
    while ((c = getopt_long(argc, argv, "h:t:s:i:p:v:cx", opts, NULL)) != -1) {
        switch(c) {
        case 'h': host=optarg; break;
        case 't': top=optarg; break;
        case 's': interval=number(optarg,1,86400); break;
        case 'i': controllerID=number(optarg,1,2147483647); break;
        case 'p': device=optarg; break;
        case 'v': level=number(optarg,1,5); break;
        case 'c': syncClock=0; break;
        case 'x': extraData=1; break;
        case 1000: slave=number(optarg,1,247); break;
        case 1001: simulate=1; break;
        case 1002: once=1; break;
        case 1003: stdoutMode=1; break;
        case 1004: help(); exit(0);
        default: help(); exit(1);
        }
    }
    if (optind != argc || !*top || strpbrk(top,"+#") || !*host || strlen(top)>950) exit(1);
    snprintf(dataTopic,sizeof dataTopic,"%s/%s%d/DATA",top,simulate?"SIM/":"",controllerID);
    snprintf(statusTopic,sizeof statusTopic,"%s/%s%d/STATUS",top,simulate?"SIM/":"",controllerID);
}
static int publish(const char *topic, const char *payload, int qos, int retain)
{
    if (stdoutMode) { puts(payload); fflush(stdout); return 0; }
    if (!atomic_load(&mqttOnline)) return MOSQ_ERR_NO_CONN;
    int rc=mosquitto_publish(mqtt,NULL,topic,(int)strlen(payload),payload,qos,retain);
    if (rc != MOSQ_ERR_SUCCESS) Logger_LogWarning("MQTT publish: %s\n",mosquitto_strerror(rc));
    return rc;
}
static void status(int online, int controller)
{
    char buf[256];
    snprintf(buf,sizeof buf,"{\"version\":\"1.0\",\"mqttOnline\":%s,\"controllerOnline\":%s,\"dateTime\":\"%s\"}",online?"true":"false",controller?"true":"false",getCurrentDateTime());
    if (!stdoutMode) publish(statusTopic,buf,1,1);
}
static int valid(const epsolarRealTimeData_t *d)
{
    const double values[]={d->pvVoltage,d->pvCurrent,d->pvPower,d->loadVoltage,d->loadCurrent,d->loadPower,d->batteryVoltage,d->batteryStateOfCharge,d->batteryMinVoltage,d->batteryMaxVoltage,d->energyConsumedToday,d->energyConsumedMonth,d->energyConsumedYear,d->energyConsumedTotal,d->energyGeneratedToday,d->energyGeneratedMonth,d->energyGeneratedYear,d->energyGeneratedTotal};
    for(size_t i=0;i<sizeof values/sizeof *values;i++) if(!isfinite(values[i]) || values[i]<0) return 0;
    return d->batteryVoltage>0 && d->batteryStateOfCharge<=100 && isfinite(d->batteryCurrent);
}
static void synthetic(epsolarRealTimeData_t *d)
{
    double wave=sin(time(NULL)/30.0);
    d->pvVoltage=38.2; d->pvCurrent=3.1+wave*.2; d->pvPower=d->pvVoltage*d->pvCurrent;
    d->batteryVoltage=13.4; d->batteryCurrent=8.2; d->batteryStateOfCharge=94;
    d->batteryMinVoltage=12.8; d->batteryMaxVoltage=14.4; d->batteryTemperature=22;
    d->loadVoltage=13.4; d->loadCurrent=.63; d->loadPower=d->loadVoltage*d->loadCurrent;
    d->controllerTemp=32; d->loadIsOn=1; d->chargerStatusNormal=1; d->chargerRunning=1;
    d->pvStatus="Normal"; d->batteryStatus="Normal"; d->batteryChargingStatus="Boost";
    d->loadLevel="Light"; d->loadControlMode="Manual";
    d->energyGeneratedToday=.82; d->energyGeneratedMonth=18.24; d->energyGeneratedYear=142.31; d->energyGeneratedTotal=821.22;
    d->energyConsumedToday=.31; d->energyConsumedMonth=8.42; d->energyConsumedYear=64.31; d->energyConsumedTotal=412.92;
    time_t now=time(NULL); struct tm tm;
    if(localtime_r(&now,&tm)) strftime(d->controllerClock,sizeof d->controllerClock,"%d/%m/%y %H:%M:%S",&tm);
}
static void waitSeconds(int n) { while(n-- > 0 && !stopping) sleep(1); }
int main(int argc,char **argv)
{
    parse(argc,argv);
    if(simulate && extraData) fprintf(stderr,"Simulation supplies base telemetry only; -x ignored.\n");
    signal(SIGINT,stopHandler); signal(SIGTERM,stopHandler);
    Logger_Initialize("/tmp/epsolar_mqtt.log",level);
    int result=EXIT_SUCCESS, connected=0, loopStarted=0, initialized=0;
    cJSON *extra=NULL;
    time_t extraAt=0;
    if (!stdoutMode) {
        if(mosquitto_lib_init()!=MOSQ_ERR_SUCCESS) {result=1; goto done;}
        initialized=1;
        mqtt=mosquitto_new(NULL,true,NULL);
        if(!mqtt) {result=1; goto done;}
        mosquitto_connect_callback_set(mqtt,onConnect);
        mosquitto_disconnect_callback_set(mqtt,onDisconnect);
        const char *will="{\"version\":\"1.0\",\"mqttOnline\":false,\"controllerOnline\":false}";
        if(mosquitto_will_set(mqtt,statusTopic,(int)strlen(will),will,1,true) || mosquitto_reconnect_delay_set(mqtt,2,30,true)) {result=1; goto done;}
        while(!stopping && mosquitto_connect_async(mqtt,host,1883,30)!=MOSQ_ERR_SUCCESS) {if(once){result=1;goto done;} waitSeconds(5);}
        if(stopping) goto done;
        if(mosquitto_loop_start(mqtt)!=MOSQ_ERR_SUCCESS) {result=1;goto done;}
        loopStarted=1;
        if(once) { for(int i=0;i<10 && !atomic_load(&mqttOnline) && !stopping;i++) waitSeconds(1); }
    }
    while(!stopping) {
        epsolarRealTimeData_t d={0};
        if(simulate) synthetic(&d);
        else {
            if(!connected) connected=epsolarModbusConnect(device,slave);
            if(!connected) {status(1,0); if(once){result=1;break;} waitSeconds(5);continue;}
            /* The controller clock drifts rapidly: sync every polling cycle intentionally. */
            if(syncClock && eps_setRealtimeClockToNow()!=0) Logger_LogWarning("Clock synchronization failed\n");
            epsolarGetRealTimeData(&d);
        }
        if(!valid(&d)) {
            Logger_LogWarning("Invalid controller telemetry; reconnecting\n");
            status(1,0);
            if(connected) epsolarModbusDisconnect();
            connected=0; cJSON_Delete(extra); extra=NULL;
            if(once){result=1;break;} waitSeconds(5);continue;
        }
        if(extraData && !simulate && (!extra || time(NULL)-extraAt>=900)) {
            cJSON *fresh=readExtraData();
            if(fresh){cJSON_Delete(extra);extra=fresh;extraAt=time(NULL);}
        }
        char *json=realTimeDataToJSON(dataTopic,&d,extra);
        status(1,1);
        if(!json || publish(dataTopic,json,0,0)!=0) {if(once) result=1;}
        free(json);
        if(once){waitSeconds(1);break;}
        waitSeconds(interval);
    }
done:
    cJSON_Delete(extra);
    if(connected) epsolarModbusDisconnect();
    if(loopStarted){status(0,0);mosquitto_disconnect(mqtt);mosquitto_loop_stop(mqtt,false);}
    if(mqtt) mosquitto_destroy(mqtt);
    if(initialized) mosquitto_lib_cleanup();
    Logger_Terminate();
    return result;
}
