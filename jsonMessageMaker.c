/*
 * File:    jsonMessagemaker.c
 * author:  patrick conroy
 *
 * The goal is to crate a JSON message that has a structure like this:
 *
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <cjson/cJSON.h>
#include "log4c.h"
#include "jsonMessageMaker.h"
#include <math.h>


#define FP21P(x) (round((x) * 10.0) / 10.0)
#define FP22P(x) (round((x) * 100.0) / 100.0)

// -----------------------------------------------------------------------------
static _Thread_local char currentDateTimeBuffer[ 80 ];
char    *getCurrentDateTime (void)
{
    //
    // Something quick and dirty... Fix this later - thread safe
    time_t  current_time;
    struct tm tmValue;
    struct tm *tmPtr;

    memset( currentDateTimeBuffer, '\0', sizeof currentDateTimeBuffer );

    /* Obtain current time as seconds elapsed since the Epoch. */
    current_time = time( NULL );
    if (current_time > 0) {
        /* Convert to local time format. */
        tmPtr = localtime_r( &current_time, &tmValue );

        if (tmPtr != NULL) {
            strftime( currentDateTimeBuffer,
                    sizeof currentDateTimeBuffer,
                    "%FT%T%z",                           // ISO 8601 Format
                    tmPtr );
        }
    }

    return &currentDateTimeBuffer[ 0 ];
}

// -----------------------------------------------------------------------------
char *realTimeDataToJSON (const char *topic, const epsolarRealTimeData_t *rtData, const cJSON *extra)
{
    //
    //  Dave Gamble's C library to create JSON
    cJSON *message = cJSON_CreateObject();
    if (!message) return NULL;

    if (!cJSON_AddStringToObject( message, "topic", topic )) goto fail;
    if (!cJSON_AddStringToObject( message, "version", "4.0" )) goto fail;

    //
    //  cJSON uses a "%1.15g" format for number formatting which means we can get some
    //  very large FP numbers in the output.  Let's round and truncate before we have cJSON
    //  format the numbers.
    //
    if (!cJSON_AddStringToObject( message, "dateTime", getCurrentDateTime() )) goto fail;
    if (!cJSON_AddStringToObject( message, "controllerDateTime", rtData-> controllerClock )) goto fail;
    if (!cJSON_AddBoolToObject( message, "isNightTime", rtData->isNightTime )) goto fail;
    if (!cJSON_AddBoolToObject( message, "loadIsOn", rtData->loadIsOn )) goto fail;

    if (!cJSON_AddNumberToObject( message, "pvVoltage", FP22P( rtData->pvVoltage ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "pvCurrent", FP22P( rtData->pvCurrent ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "pvPower", FP22P( rtData->pvPower ) )) goto fail;
    if (!cJSON_AddStringToObject( message, "pvStatus", rtData->pvStatus )) goto fail;

    if (!cJSON_AddNumberToObject( message, "loadVoltage", FP22P( rtData->loadVoltage ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "loadCurrent", FP22P( rtData->loadCurrent ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "loadPower", FP22P( rtData->loadPower ) )) goto fail;
    if (!cJSON_AddStringToObject( message, "loadLevel", rtData->loadLevel )) goto fail;
    if (!cJSON_AddStringToObject( message, "loadControlMode", rtData->loadControlMode )) goto fail;

    if (!cJSON_AddNumberToObject( message, "batterySOC", rtData->batteryStateOfCharge )) goto fail;
    if (!cJSON_AddNumberToObject( message, "batteryVoltage", FP22P( rtData->batteryVoltage ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "batteryCurrent", FP22P( rtData->batteryCurrent ) )) goto fail;
    if (!cJSON_AddStringToObject( message, "batteryStatus", rtData->batteryStatus )) goto fail;
    if (!cJSON_AddNumberToObject( message, "batteryMaxVoltage", FP22P( rtData->batteryMaxVoltage ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "batteryMinVoltage", FP22P( rtData->batteryMinVoltage ) )) goto fail;
    if (!cJSON_AddStringToObject( message, "batteryChargingStatus", rtData->batteryChargingStatus )) goto fail;

    //
    // Been seeing some spurious values coming thru. We'll ignore them from now on
    if ( (rtData->batteryTemperature >= -50.0) && (rtData->batteryTemperature <= 150.0)) {
        if (!cJSON_AddNumberToObject( message, "batteryTemperature", FP21P( rtData->batteryTemperature ) )) goto fail;
    } else
        Logger_LogWarning( "Battery Temperature out of range. Ignoring: %f\n", rtData->batteryTemperature );

    if ( (rtData->controllerTemp >= -50.0) && (rtData->controllerTemp <= 150.0)) {
        if (!cJSON_AddNumberToObject( message, "controllerTemperature", FP21P( rtData->controllerTemp ) )) goto fail;
    } else
        Logger_LogWarning( "Controller Temperature out of range. Ignoring: %f\n", rtData->controllerTemp );

    if (!cJSON_AddStringToObject( message, "chargerStatusNormal", (rtData->chargerStatusNormal ? "Yes" : "No" ))) goto fail;
    if (!cJSON_AddStringToObject( message, "chargerRunning", (rtData->chargerRunning ? "Yes" : "No" ))) goto fail;
    if (!cJSON_AddNumberToObject( message, "deviceArrayChargingStatusBits", rtData->controllerStatusBits )) goto fail;

    if (!cJSON_AddNumberToObject( message, "energyConsumedToday", FP22P( rtData->energyConsumedToday ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyConsumedMonth", FP22P( rtData->energyConsumedMonth ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyConsumedYear", FP22P( rtData->energyConsumedYear ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyConsumedTotal", FP22P( rtData->energyConsumedTotal ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyGeneratedToday", FP22P( rtData->energyGeneratedToday ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyGeneratedMonth", FP22P( rtData->energyGeneratedMonth ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyGeneratedYear", FP22P( rtData->energyGeneratedYear ) )) goto fail;
    if (!cJSON_AddNumberToObject( message, "energyGeneratedTotal", FP22P( rtData->energyGeneratedTotal ) )) goto fail;

    //
    //  New - let's see if we can pull some other data out
    if (extra) {
        const cJSON *item;
        cJSON_ArrayForEach(item, extra) {
            cJSON *copy = cJSON_Duplicate(item, 1);
            if (!copy || !cJSON_AddItemToObject(message, item->string, copy)) {
                cJSON_Delete(copy);
                goto fail;
            }
        }
    }
    //
    //  From the cJSON notes: Important: If you have added an item to an array
    //  or an object already, you mustn't delete it with cJSON_Delete. Adding
    //  it to an array or object transfers its ownership so that when that
    //  array or object is deleted, it gets deleted as well.
    //char *string = cJSON_Print( message );
    char *string = cJSON_PrintUnformatted( message );
    cJSON_Delete( message );

    return string;
fail:
    cJSON_Delete(message);
    return NULL;
}
/*
 */


cJSON *readExtraData(void)
{
    cJSON *message = cJSON_CreateObject();
    if (!message) return NULL;

        if (!cJSON_AddNumberToObject( message, "BatteryRealRatedVoltage", FP22P(eps_getBatteryRealRatedVoltage() ) )) goto fail;
        uint16_t bits = eps_getBatteryStatusBits();

        if (!cJSON_AddStringToObject( message, "BatteryRatedVoltageCode", eps_getBatteryRatedVoltageCode() )) goto fail;
        if (!cJSON_AddStringToObject( message, "BatteryStatusInnerResistance", eps_getBatteryStatusInnerResistance( bits ) )) goto fail;
        if (!cJSON_AddStringToObject( message, "BatteryStatusIdentification", eps_getBatteryStatusIdentification( bits ) )) goto fail;

        bits = eps_getChargingEquipmentStatusBits();
        if (!cJSON_AddStringToObject( message, "ChargingEquipmentStatusInputVoltageStatus", eps_getChargingEquipmentStatusInputVoltageStatus( bits ) )) goto fail;


        if (!cJSON_AddBoolToObject( message, "isChargingMOSFETShorted", isChargingMOSFETShorted( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isChargingMOSFETOpen", isChargingMOSFETOpen( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isAntiReverseMOSFETShort", isAntiReverseMOSFETShort( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isInputOverCurrent", isInputOverCurrent( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isLoadOverCurrent", isLoadOverCurrent( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isLoadShorted", isLoadShorted( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isLoadMOSFETShorted", isLoadMOSFETShorted( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDisequilibriumInThreeCircuits", isDisequilibriumInThreeCircuits( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isPVInputShorted", isPVInputShorted( bits ) )) goto fail;

        bits = eps_getDischargingEquipmentStatusBits();
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusShorted", isDischargeStatusShorted( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusUnableToDischarge", isDischargeStatusUnableToDischarge( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusUnableToStopDischarge", isDischargeStatusUnableToStopDischarge( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusOutputVoltageAbnormal", isDischargeStatusOutputVoltageAbnormal( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusInputOverVoltage", isDischargeStatusInputOverVoltage( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusShortedInHighVoltage", isDischargeStatusShortedInHighVoltage( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusBoostOverVoltage", isDischargeStatusBoostOverVoltage( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isPVisDischargeStatusOutputOverVoltageInputShorted", isDischargeStatusOutputOverVoltage( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusNormal", isDischargeStatusNormal( bits ) )) goto fail;
        if (!cJSON_AddBoolToObject( message, "isDischargeStatusRunning", isDischargeStatusRunning( bits ) )) goto fail;


        if (!cJSON_AddNumberToObject( message, "RatedChargingCurrent", FP22P(eps_getRatedChargingCurrent() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "RatedLoadCurrent", FP22P(eps_getRatedLoadCurrent() ) )) goto fail;

        if (!cJSON_AddNumberToObject( message, "BoostDuration", eps_getBoostDuration() )) goto fail;
        if (!cJSON_AddNumberToObject( message, "EqualizeDuration", eps_getEqualizeDuration() )) goto fail;


        if (!cJSON_AddStringToObject( message, "BatteryType", eps_getBatteryType() )) goto fail;
        if (!cJSON_AddNumberToObject( message, "BatteryCapacity", eps_getBatteryCapacity() )) goto fail;

        if (!cJSON_AddNumberToObject( message, "HighVoltageDisconnect", FP22P(eps_getHighVoltageDisconnect() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "ChargingLimitVoltage", FP22P(eps_getChargingLimitVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "OverVoltageReconnect", FP22P(eps_getOverVoltageReconnect() ) )) goto fail;

        if (!cJSON_AddNumberToObject( message, "EqualizationVoltage", FP22P(eps_getEqualizationVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "BoostingVoltage", FP22P(eps_getBoostingVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "FloatingVoltage", FP22P(eps_getFloatingVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "BoostReconnectVoltage", FP22P(eps_getBoostReconnectVoltage() ) )) goto fail;

        if (!cJSON_AddNumberToObject( message, "LowVoltageReconnectVoltage", FP22P(eps_getLowVoltageReconnectVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "UnderVoltageWarningRecoverVoltage", FP22P(eps_getUnderVoltageWarningRecoverVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "UnderVoltageWarningVoltage", FP22P(eps_getUnderVoltageWarningVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "LowVoltageDisconnectVoltage", FP22P(eps_getLowVoltageDisconnectVoltage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "DischargingLimitVoltage", FP22P(eps_getDischargingLimitVoltage() ) )) goto fail;

        if (!cJSON_AddNumberToObject( message, "DischargingPercentage", FP22P(eps_getDischargingPercentage() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "ChargingPercentage", FP22P(eps_getChargingPercentage() ) )) goto fail;

        if (!cJSON_AddNumberToObject( message, "BatteryTemperatureWarningUpperLimit", FP22P(eps_getBatteryTemperatureWarningUpperLimit() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "BatteryTemperatureWarningLowerLimit", FP22P(eps_getBatteryTemperatureWarningLowerLimit() ) )) goto fail;

        if (!cJSON_AddNumberToObject( message, "ControllerInnerTemperatureUpperLimit", FP22P(eps_getControllerInnerTemperatureUpperLimit() ) )) goto fail;
        if (!cJSON_AddNumberToObject( message, "ControllerInnerTemperatureUpperLimitRecover", FP22P(eps_getControllerInnerTemperatureUpperLimitRecover() ) )) goto fail;

    return message;
fail:
    cJSON_Delete(message);
    return NULL;
}
