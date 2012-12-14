/*
** Copyright 2008, The Android Open-Source Project
** Copyright (c) 2012, The Linux Foundation. All rights reserved.
** Not a Contribution. Apache license notifications and license are retained
** for attribution purposes only.
** Licensed under the Apache License, Version 2.0 (the "License");
** you may not use this file except in compliance with the License.
** You may obtain a copy of the License at
**
**     http://www.apache.org/licenses/LICENSE-2.0
**
** Unless required by applicable law or agreed to in writing, software
** distributed under the License is distributed on an "AS IS" BASIS,
** WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
** See the License for the specific language governing permissions and
** limitations under the License.
*/

#ifndef DEBUG_H
#define DEBUG_H

#include <stdio.h>

#define LOG_TAG "RPC"

#ifndef LINUX_HOST
#include <utils/Log.h>
#endif

#ifdef RPC_LOG_TO_STDOUT_ONLY
#define PRINT(x...) do {                                    \
        fprintf(stdout, "%s(%d) ", __FUNCTION__, __LINE__); \
        fprintf(stdout, ##x);                               \
    } while(0)
#elif defined(RPC_LOG_TO_STDOUT_AND_LOG)
#define PRINT(x...) do {                                    \
        fprintf(stdout, "%s(%d) ", __FUNCTION__, __LINE__); \
        fprintf(stdout, ##x);                               \
        ALOGI(x);                               \
    } while(0)
#else
#define PRINT(x...) ALOGI(x)
#endif

#ifdef DEBUG
#define D(x...) PRINT(x...)
#else
#define D(x...) do { } while(0)
#endif

#ifdef VERBOSE
#define V(x...) PRINT(x...)
#else
#define V(x...) do { } while(0)
#endif

#ifdef RPC_LOG_TO_STDOUT_ONLY
#define LIBRPC_DEBUG(x...) printf(x)
#else
#define LIBRPC_DEBUG(x...)  do{ \
		SLOGD(x);  	\
    } while(0)
#endif

#ifdef RPC_LOG_TO_STDOUT_ONLY
#define E(x...) do {                                        \
        fprintf(stderr, "%s(%d) ", __FUNCTION__, __LINE__); \
        fprintf(stderr, ##x);                               \
	printf(x); \
    } while(0)
#else
#define E(x...) do {                                        \
        fprintf(stderr, "%s(%d) ", __FUNCTION__, __LINE__); \
        fprintf(stderr, ##x);                               \
	ALOGE(x); \
    } while(0)
#endif

#define FAILIF(cond, msg...) do {                                              \
        if (__builtin_expect (cond, 0)) {                                      \
            fprintf(stderr, "%s:%s:(%d): ", __FILE__, __FUNCTION__, __LINE__); \
            fprintf(stderr, ##msg);                                            \
            ALOGE(msg);                                                         \
        }                                                                      \
    } while(0)

#endif/*DEBUG_H*/
