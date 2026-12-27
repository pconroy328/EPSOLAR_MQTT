#ifndef JSON_MESSAGE_MAKER_H
#define JSON_MESSAGE_MAKER_H
#include <cjson/cJSON.h>
#include "libepsolar.h"
char *getCurrentDateTime(void);
char *realTimeDataToJSON(const char *, const epsolarRealTimeData_t *, const cJSON *);
cJSON *readExtraData(void);
#endif
