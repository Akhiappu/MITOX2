#ifndef S3_H
#define S3_H

#include <Arduino.h>

bool config_file_check(bool checkFirmware);
int compareFirmwareVersions(String newVersion,
                            const char *currentVersion);

#endif