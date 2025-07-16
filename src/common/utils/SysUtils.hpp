/**************************************************************************************************
 *
 * Copyright (c) 2019-2024 Axera Semiconductor Co., Ltd. All Rights Reserved.
 *
 * This source file is the property of Axera Semiconductor Co., Ltd. and
 * may not be copied or distributed in any isomorphic form without the prior
 * written consent of Axera Semiconductor Co., Ltd.
 *
 **************************************************************************************************/

#pragma once
#include <stdio.h>
#include <unistd.h>
#include <string>
#include <sys/statfs.h>
#include "GlobalDef.h"
#include "AppLog.hpp"
#include "ax_base_type.h"

#define SYSUTILS "SysUtils"

typedef struct {
	double user;
	double nice;
	double system;
	double idle;
	double iowait;
	double irq;
	double softirq;

	double steal, guest, guest_nice;
} cpu_stat_t;

typedef struct {
	int integer;
	int decimal;
} cpu_stat_result_t;

typedef struct {
	int total; // KB
	int used; // KB

	int usage;
} mem_stat_t;

class CSysUtils {
public:
    CSysUtils(AX_VOID) = default;
    ~CSysUtils(AX_VOID) = default;

    static AX_BOOL GetUID(AX_CHAR* szUid, AX_U32 nSize) {
        if (nullptr == szUid || 0 == nSize) {
            return AX_FALSE;
        }

        constexpr AX_CHAR DEV_PATH[] = "/proc/ax_proc/uid";
        FILE* pFile = NULL;
        pFile = fopen(DEV_PATH, "r");
        if (pFile) {
            fread(&szUid[0], nSize, 1, pFile);
            fclose(pFile);
        } else {
            LOG_MM_E(SYSUTILS, "open %s fail", DEV_PATH);
            return AX_FALSE;
        }

        return AX_TRUE;
    }
    static AX_BOOL GetBoardID(AX_CHAR* szBoardID, AX_U32 nSize) {
        if (nullptr == szBoardID || 0 == nSize) {
            return AX_FALSE;
        }

        constexpr AX_CHAR DEV_PATH[] = "/proc/ax_proc/board_id";
        FILE* pFile = NULL;
        pFile = fopen(DEV_PATH, "r");
        if (pFile) {
            fread(&szBoardID[0], nSize, 1, pFile);
            fclose(pFile);
        } else {
            LOG_MM_E(SYSUTILS, "open %s fail", DEV_PATH);
            return AX_FALSE;
        }

        return AX_TRUE;
    }
    static AX_BOOL GetChipID(AX_CHAR* szChipID, AX_U32 nSize) {
        if (nullptr == szChipID || 0 == nSize) {
            return AX_FALSE;
        }

        constexpr AX_CHAR DEV_PATH[] = "/proc/ax_proc/chip_type";
        FILE *pFile = NULL;
        pFile = fopen(DEV_PATH, "r");
        if (pFile) {
            fread(&szChipID[0], nSize, 1, pFile);
            fclose(pFile);
        } else {
            LOG_MM_E(SYSUTILS, "open %s fail", DEV_PATH);
            return AX_FALSE;
        }

        return AX_TRUE;
    }
	static std::string GetSdkVersion() {
		string strSdkVer{"Unknown"};
		if (FILE* fp = fopen("/proc/ax_proc/version", "r")) {
			constexpr AX_U32 SDK_VERSION_PREFIX_LEN = strlen("Ax_Version") + 1;
			AX_CHAR szSdkVer[64] = {0};
			fread(&szSdkVer[0], 64, 1, fp);
			fclose(fp);
			szSdkVer[strlen(szSdkVer) - 1] = 0;
			strSdkVer = szSdkVer + SDK_VERSION_PREFIX_LEN;
		}

		return strSdkVer;
	}
    static int GetCPUTemp() {
        int ret = 0;
		FILE *fp;
		char raw_temp[7];

		fp = fopen("/sys/class/thermal/thermal_zone0/temp", "r");
		if (fp == NULL)
			return -1;

		if (fgets(raw_temp, sizeof(raw_temp), fp) != NULL)
			ret = atoi(raw_temp) / 1000;
		else
			ret = -1;

		fclose(fp);
		return ret;
    }
    static int GetCPUUsage(cpu_stat_t* start, cpu_stat_result_t* cpu) {
        cpu_stat_t end = { 0 };
		if (GetCPUStat(&end) < 0)
			return -1;

		double use_start = (start->user + start->nice + start->system);
		double use_end = (end.user + end.nice + end.system);

		double total_start = (use_start + start->idle);
		double total_end = (use_end + end.idle);

		double occupy = (use_end - use_start) / (total_end - total_start);

		cpu->integer = (int)(occupy * 100);
		cpu->decimal = (int)(occupy * 10000);

		*start = end;

		return cpu->integer;
    }
    static int GetNPUUsage() {
		enableNPUInfo();

		int ret = 0;
		FILE *fp;
		char buf[128] = { 0 };
		int used = 0;
		int total = 0;
		int i = 0;

		fp = popen("cat /proc/ax_proc/npu/top | grep utilization | tr ':' ' '", "r");
		if (fp == NULL)
			return -1;

		while (fgets(buf, sizeof(buf), fp) != NULL) {
			sscanf(buf, "utilization %d%%", &used);
			total += used;
			i++;
		}

		pclose(fp);

		total = total / i;
		if (!ret)
			ret = total;
		return ret;
	}
    static int GetMEMUsage(mem_stat_t *mem) {
		int ret = 0;
		FILE *fp = NULL;
		char buf[128] = { 0 };
		int available = 0;
		int free = 0;

		if (mem == NULL)
			return -1;

		fp = fopen("/proc/meminfo", "r");
		if (fp == NULL)
			return -1;

		if (fgets(buf, sizeof(buf), fp))
			sscanf(buf, "MemTotal: %d kB", &mem->total);
		else
			ret = -1;

		if (fgets(buf, sizeof(buf), fp))
			sscanf(buf, "MemFree: %d kB", &free);
		else
			ret = -1;

		if (fgets(buf, sizeof(buf), fp))
			sscanf(buf, "MemAvailable: %d kB", &available);
		else
			ret = -1;

		fclose(fp);

		mem->used = mem->total - available;
		mem->usage = 100 * mem->used / mem->total;
		if (!ret)
			ret = mem->usage;

		return ret;
	}
    static int GetCMMUsage(mem_stat_t *cmm) {
		int ret = 0;
		FILE *fp = NULL;
		char buf[256] = { 0 };

		if (cmm == NULL)
			return -1;

		fp = popen("cat /proc/ax_proc/mem_cmm_info | grep total | tr ',' ' '", "r");
		if (fp == NULL)
			return -1;

		if (fgets(buf, sizeof(buf), fp))
			sscanf(buf, "%*s size=%dKB %*s used=%dKB", &cmm->total, &cmm->used);
		else
			ret = -1;

		pclose(fp);

		cmm->usage = 100 * cmm->used / cmm->total;
		if (!ret)
			ret = cmm->usage;

		return ret;
	}
	static int GetMMCUsage(mem_stat_t *mmc, const char *file) {
		struct statfs diskInfo;

		if (statfs(file, &diskInfo))
			return -1;

		mmc->total = diskInfo.f_blocks * diskInfo.f_bsize / 1024;
		mmc->used = (diskInfo.f_blocks - diskInfo.f_bfree) * diskInfo.f_bsize / 1024;
		mmc->usage = 100 * mmc->used / mmc->total;

		return mmc->usage;
	}
	static int GetCPUStat(cpu_stat_t *cpu) {
		int ret = 0;
		FILE *fp;

		fp = fopen("/proc/stat", "r");
		if (fp == NULL)
			return -1;

		char buf[128];
		if (fgets(buf, sizeof(buf), fp))
			sscanf(buf, "cpu %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf",
				&cpu->user, &cpu->nice, &cpu->system, &cpu->idle,
				&cpu->iowait, &cpu->irq, &cpu->softirq,
				&cpu->steal, &cpu->guest, &cpu->guest_nice);
		else
			ret = -1;

		fclose(fp);
		return ret;
	}

private:
    static int enableNPUInfo() {
		int ret = 0;
		FILE *fp;
		char enable;

		fp = fopen("/proc/ax_proc/npu/enable", "rw");
		if (fp == NULL)
			return -1;

		if (fread(&enable, sizeof(char), sizeof(enable), fp)) {
			if (enable == '0') {
				system("echo 1 > /proc/ax_proc/npu/enable");
			}
		} else
			ret = -1;

		fclose(fp);
		return ret;
	}
};