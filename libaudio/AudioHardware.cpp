/*
** Copyright 2008, Google Inc.
** Copyright (c) 2009, Code Aurora Forum.All rights reserved.
**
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

#include <math.h>

//#define LOG_NDEBUG 0
#define LOG_TAG "AudioHardwareMSMQSD"
#include <utils/Log.h>
#include <utils/String8.h>

#include <stdio.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dlfcn.h>
#include <fcntl.h>

// hardware specific functions
#include <media/AudioRecord.h>

#include "AudioHardware.h"
#define LOG_SND_RPC 0  // Set to 1 to log sound RPC's

namespace android {

const uint32_t AudioHardware::inputSamplingRates[] = {
        8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000
};
/* When this macro is non-zero, we initialize playback and recording
 * only once--when we construct the AudioHardwareMSM72xx class--and 
 * deinitialize them in this class' destructor.  When the macro is 
 * set to zero, we initialize playback and recording before we start
 * the respective operation, and deinitialize them after we stop that
 * operation.
 */
#define INIT_AUDIO_ONCE (0)
static int get_audpp_filter(void);
static int msm72xx_enable_audpp(uint16_t enable_mask, uint32_t device);

static struct rx_iir_filter iir_cfg[3];
static struct adrc_filter adrc_cfg[3];
static uint16_t adrc_flag[3];
static uint16_t eq_flag;
static uint16_t rx_iir_flag[3];
static bool audpp_filter_inited = false;
static bool mEnableTTYVoiceLevel = false;

static uint32_t SND_DEVICE_CURRENT=-1;
static uint32_t SND_DEVICE_HANDSET=-1;
static uint32_t SND_DEVICE_SPEAKER=-1;            
static uint32_t SND_DEVICE_BT=-1;
static uint32_t SND_DEVICE_BT_EC_OFF=-1;
static uint32_t SND_DEVICE_HEADSET=-1;
static uint32_t SND_DEVICE_HEADSET_AND_SPEAKER=-1;
static uint32_t SND_DEVICE_IN_S_SADC_OUT_HANDSET=-1;
static uint32_t SND_DEVICE_IN_S_SADC_OUT_SPEAKER_PHONE=-1;
static uint32_t SND_DEVICE_TTY_HEADSET=-1;
static uint32_t SND_DEVICE_TTY_HCO=-1;
static uint32_t SND_DEVICE_TTY_VCO=-1;

#ifdef SURF8K
static int fd_voice_device = -1;
#define SND_METHOD_MASTERVOL 1

#define PCM_OUT_DEVICE "/dev/msm_pcm"
#define PCM_IN_DEVICE "/dev/msm_pcm_in"
#define PCM_CTL_DEVICE "/dev/msm_pcm_ctl" 
#else
#define PCM_OUT_DEVICE "/dev/msm_pcm_out"
#define PCM_IN_DEVICE "/dev/msm_pcm_in"
#define PCM_CTL_DEVICE "/dev/msm_pcm_ctl"
#define VOICE_MEMO_DEVICE "/dev/msm_voicememo"
#endif

// Audio V2 implementation specific
#ifdef AUDIOV2

static int fd_audio_devctl = -1;
static uint32_t SND_DEVICE_FMRADIO_RX = -1;
bool VoiceDeviceIsEnabled = false;
struct msm_snd_device_list dev_list;
struct msm_audio_route_config route_cfg;

#define AUDIO_DEV_CTRL "/dev/msm_audio_dev_ctrl"
#define PCM_DEC_DEVICE "/dev/msm_pcm_dec"
#endif

// ----------------------------------------------------------------------------

AudioHardware::AudioHardware() :
    mInit(false), mMicMute(false), mBluetoothNrec(true), mBluetoothId(0),
    mOutput(0), mInput(0), mSndEndpoints(NULL)
  {
   if (get_audpp_filter() == 0) {
	   audpp_filter_inited = true;
   }

#if INIT_AUDIO_ONCE
    if (msm72xx_init_record()) {
        LOGE("msm72xx_init_record failed");
        return;
    }
#endif

#ifndef SURF8K
    m7xsnddriverfd = open("/dev/msm_snd", O_RDWR);
    if (m7xsnddriverfd >= 0) {
        int rc = ioctl(m7xsnddriverfd, SND_GET_NUM_ENDPOINTS, &mNumSndEndpoints);
        if (rc >= 0) {
            mSndEndpoints = new msm_snd_endpoint[mNumSndEndpoints];
            mInit = true;
            LOGV("constructed (%d SND endpoints)", rc);
            struct msm_snd_endpoint *ept = mSndEndpoints;
            for (int cnt = 0; cnt < mNumSndEndpoints; cnt++, ept++) {
                ept->id = cnt;
                ioctl(m7xsnddriverfd, SND_GET_ENDPOINT, ept);
                LOGV("cnt = %d ept->name = %s ept->id = %d\n", cnt, ept->name, ept->id);
#define CHECK_FOR(desc) if (!strcmp(ept->name, #desc)) SND_DEVICE_##desc = ept->id;
                CHECK_FOR(CURRENT);
                CHECK_FOR(HANDSET);
                CHECK_FOR(SPEAKER);
                CHECK_FOR(BT);
                CHECK_FOR(BT_EC_OFF);
                CHECK_FOR(HEADSET);
                CHECK_FOR(HEADSET_AND_SPEAKER);
                CHECK_FOR(IN_S_SADC_OUT_HANDSET);
                CHECK_FOR(IN_S_SADC_OUT_SPEAKER_PHONE);
                CHECK_FOR(TTY_HEADSET);
                CHECK_FOR(TTY_HCO);
                CHECK_FOR(TTY_VCO);
#undef CHECK_FOR
            }
        }
        else LOGE("Could not retrieve number of MSM SND endpoints.");

        int AUTO_VOLUME_ENABLED = 1; // setting enabled as default

        static const char *const path = "/system/etc/AutoVolumeControl.txt";
        int txtfd;
        struct stat st;
        char *read_buf;

        txtfd = open(path, O_RDONLY);
        if (txtfd < 0) {
            LOGE("failed to open AUTO_VOLUME_CONTROL %s: %s (%d)",
                  path, strerror(errno), errno);
        }
        else {
            if (fstat(txtfd, &st) < 0) {
                LOGE("failed to stat %s: %s (%d)",
                      path, strerror(errno), errno);
                close(txtfd);
            }

            read_buf = (char *) mmap(0, st.st_size,
                        PROT_READ | PROT_WRITE,
                        MAP_PRIVATE,
                        txtfd, 0);

            if (read_buf == MAP_FAILED) {
                LOGE("failed to mmap parameters file: %s (%d)",
                      strerror(errno), errno);
                close(txtfd);
            }

            if(read_buf[0] =='0')
               AUTO_VOLUME_ENABLED = 0;

            munmap(read_buf, st.st_size);
            close(txtfd);
        }

        ioctl(m7xsnddriverfd, SND_AVC_CTL, &AUTO_VOLUME_ENABLED);
        ioctl(m7xsnddriverfd, SND_AGC_CTL, &AUTO_VOLUME_ENABLED);
    }
    else LOGE("Could not open MSM SND driver.");
#else
    SND_DEVICE_HEADSET=AudioSystem::ROUTE_HEADSET;
    SND_DEVICE_HANDSET=AudioSystem::ROUTE_EARPIECE;
    SND_DEVICE_BT=AudioSystem::ROUTE_BLUETOOTH_SCO;
    SND_DEVICE_SPEAKER=AudioSystem::ROUTE_SPEAKER;
    SND_DEVICE_HEADSET_AND_SPEAKER=AudioSystem::ROUTE_HEADSET
                                    | AudioSystem::ROUTE_SPEAKER;
    SND_DEVICE_TTY_HEADSET=AudioSystem::ROUTE_TTY_DEVICE_FULL;
    SND_DEVICE_TTY_HCO=AudioSystem::ROUTE_TTY_DEVICE_HCO;
    SND_DEVICE_TTY_VCO=AudioSystem::ROUTE_TTY_DEVICE_VCO;
    mInit = true;
#endif  // SURF8K

#ifdef AUDIOV2

    fd_audio_devctl = open(AUDIO_DEV_CTRL, O_RDWR);

    if (fd_audio_devctl > 0)
    {
       int rc = ioctl(fd_audio_devctl, AUDIO_GET_NUM_SND_DEVICE, &dev_list.num_dev);
       if (rc < 0) {
         LOGE("Unable to get number of snd device\n");
         return;
       }

       dev_list.list = (msm_snd_device_info *) malloc(dev_list.num_dev * sizeof(struct msm_snd_device_info));

       if (!dev_list.list) {
         LOGE("Unable to allocate memory for device list\n");
         return;
       }

       rc = ioctl(fd_audio_devctl, AUDIO_GET_SND_DEVICES, &dev_list);
       if (rc < 0) {
         LOGE("Unable to get device list\n");
         return;
       }

       int nNumDevices = 0;

       for (nNumDevices = 0; nNumDevices < dev_list.num_dev; nNumDevices++) {
          LOGI("device id=%d name=%s cap %x\n", dev_list.list[nNumDevices].dev_id,
           dev_list.list[nNumDevices].dev_name, dev_list.list[nNumDevices].dev_cap);

          if (dev_list.list[nNumDevices].dev_cap & MSM_SNDDEV_CAP_VOICE) {
                if (dev_list.list[nNumDevices].dev_cap & MSM_SNDDEV_CAP_RX) {
                   route_cfg.stream_type = AUDIO_ROUTE_STREAM_VOICE_RX;
                   route_cfg.dev_id = dev_list.list[nNumDevices].dev_id;
                   rc = ioctl(fd_audio_devctl, AUDIO_ROUTE_STREAM, &route_cfg);
                   if (rc < 0) {
                      LOGE("Unable route voice rx\n");
                   }
                } else if (dev_list.list[nNumDevices].dev_cap & MSM_SNDDEV_CAP_TX) {
                   route_cfg.stream_type = AUDIO_ROUTE_STREAM_VOICE_TX;
                   route_cfg.dev_id = dev_list.list[nNumDevices].dev_id;
                   rc = ioctl(fd_audio_devctl, AUDIO_ROUTE_STREAM, &route_cfg);
                   if (rc < 0) {
                      LOGE("Unable route voice tx\n");
                   }
                }
          }
       }

       mInit = true;

       VoiceDeviceIsEnabled = false;

       SND_DEVICE_HANDSET=AudioSystem::ROUTE_EARPIECE;
       SND_DEVICE_FMRADIO_RX=AudioSystem::ROUTE_FMRADIO;

    }
    else
    {
      LOGE("Audio Control opening device failed");
    }
#endif
}

AudioHardware::~AudioHardware()
{
    delete mInput;
    delete mOutput;
    delete [] mSndEndpoints;

#ifndef SURF8K
    LOGE("Closing the Sound driver");
    if (m7xsnddriverfd > 0)
    {
      close(m7xsnddriverfd);
    }
#endif

#if AUDIOV2
    if (fd_audio_devctl > 0)
    {
      close(fd_audio_devctl);
      fd_audio_devctl = -1;
      free(dev_list.list);
    }
#endif

#if INIT_AUDIO_ONCE
    msm72xx_deinit_record();
#endif
    mInit = false;
}

status_t AudioHardware::initCheck()
{
    return mInit ? NO_ERROR : NO_INIT;
}

AudioStreamOut* AudioHardware::openOutputStream(
        int format, int channelCount, uint32_t sampleRate, status_t *status)
{
    Mutex::Autolock lock(mLock);

    // only one output stream allowed
    if (mOutput) {
        if (status) {
            *status = INVALID_OPERATION;
        }
        return 0;
    }
    
    // create new output stream
    AudioStreamOutMSM72xx* out = new AudioStreamOutMSM72xx();
    status_t lStatus = out->set(this, format, channelCount, sampleRate);
    if (status) {
        *status = lStatus;
    }
    if (lStatus == NO_ERROR) {
        mOutput = out;
    } else {
        delete out;
    }
    return mOutput;
}

void AudioHardware::closeOutputStream(AudioStreamOutMSM72xx* out) {
    Mutex::Autolock lock(mLock);
    if (mOutput != out) {
        LOGW("Attempt to close invalid output stream");
    }
    else {
        mOutput = 0;
    }
}

AudioStreamIn* AudioHardware::openInputStream(
        int inputSource, int format, int channelCount, uint32_t sampleRate,
        status_t *status, AudioSystem::audio_in_acoustics acoustic_flags)
{
    // check for valid input source
    if ((inputSource < AudioRecord::DEFAULT_INPUT) ||
        (inputSource >= AudioRecord::NUM_INPUT_SOURCES)) {
        return 0;
    }

    mLock.lock();
    // input stream already open?
    if (mInput) {
        if (status) {
            *status = INVALID_OPERATION;
        }
        mLock.unlock();
        return 0;
    }

    LOGE("The Input Source received is %d", inputSource);

    AudioStreamInMSM72xx* in = new AudioStreamInMSM72xx();
    status_t lStatus = in->set(this, inputSource, format, channelCount, sampleRate, acoustic_flags);
    if (status) {
        *status = lStatus;
    }
    if (lStatus != NO_ERROR) {
        mLock.unlock();
        delete in;
        return 0;
    }

    mInput = in;
    mLock.unlock();

    return mInput;
}

void AudioHardware::closeInputStream(AudioStreamInMSM72xx* in) {
    Mutex::Autolock lock(mLock);
    if (mInput != in) {
        LOGW("Attempt to close invalid input stream");
    }
    else {
        mInput = 0;
    }
}

bool AudioHardware::checkOutputStandby()
{
    if (mOutput)
        if (!mOutput->checkStandby())
            return false;

    return true;
}

status_t AudioHardware::setMicMute(bool state)
{
    Mutex::Autolock lock(mLock);
    return setMicMute_nosync(state);
}

// always call with mutex held
status_t AudioHardware::setMicMute_nosync(bool state)
{
    if (mMicMute != state) {
        mMicMute = state;
        return doAudioRouteOrMute(SND_DEVICE_CURRENT);
    }
    return NO_ERROR;
}

status_t AudioHardware::getMicMute(bool* state)
{
    *state = mMicMute;
    return NO_ERROR;
}

status_t AudioHardware::setParameter(const char *key, const char *value)
{
    LOGV("%s key = %s value = %s\n", __FUNCTION__, key, value);

 if (key == NULL || value == NULL) {
        LOGE("%s called with null argument, ignoring (key = %s, value = %s",
             __FUNCTION__, key, value);
        return BAD_VALUE;
    }

    const char BT_NREC_KEY[] = "bt_headset_nrec";
    const char BT_NAME_KEY[] = "bt_headset_name";
    const char BT_NREC_VALUE_ON[] = "on";

    if (!strncmp(key, BT_NREC_KEY, sizeof(BT_NREC_KEY))) {
        if (!strncmp(value, BT_NREC_VALUE_ON, sizeof(BT_NREC_VALUE_ON))) {
            mBluetoothNrec = true;
        } else {
            mBluetoothNrec = false;
            LOGI("Turning noise reduction and echo cancellation off for BT "
                 "headset");
        }
        doRouting();
    } else if (!strncmp(key, BT_NAME_KEY, sizeof(BT_NAME_KEY))) {
        mBluetoothId = 0;
        for (int i = 0; i < mNumSndEndpoints; i++) {
            if (!strcasecmp(value, mSndEndpoints[i].name)) {
                mBluetoothId = mSndEndpoints[i].id;
                LOGI("Using custom acoustic parameters for %s", value);
                break;
            }
        }
        if (mBluetoothId == 0) {
            LOGI("Using default acoustic parameters "
                 "(%s not in acoustic database)", value);
            doRouting();
        }
    }

    return NO_ERROR;
}

int check_and_set_audpp_parameters(char *buf, int size)
{
    char *p, *ps;
    static const char *const seps = ",";
    int table_num;
    int i, j;
    int device_id = 0;
    eq_filter_type eq[12];
    eqalizer eqalizer;
    int fd;
    void *audioeq;
    void *(*eq_cal)(int32_t, int32_t, int32_t, uint16_t, int32_t, int32_t *, int32_t *, uint16_t *);
    uint16_t numerator[6];
    uint16_t denominator[4];
    uint16_t shift[2];

    fd = open(PCM_CTL_DEVICE, O_RDWR);
    if (fd < 0) {
        LOGE("Cannot open PCM Ctl device");
        return -EPERM;
    }
    if ((buf[0] == 'A') && ((buf[1] == '1') || (buf[1] == '2') || (buf[1] == '3'))) {
        /* IIR filter */
        if(buf[1] == '1') device_id=0;
        if(buf[1] == '2') device_id=1;
        if(buf[1] == '3') device_id=2;
	if (!(p = strtok(buf, ",")))
            goto token_err;
	
	/* Table header */	
        table_num = strtol(p + 1, &ps, 10);
        if (!(p = strtok(NULL, seps)))
            goto token_err;
    	/* Table description */
    	if (!(p = strtok(NULL, seps)))
            goto token_err;

	for (i = 0; i < 48; i++) {
	    j = (i >= 40)? i : ((i % 2)? (i - 1) : (i + 1));
            iir_cfg[device_id].iir_params[j] = (uint16_t)strtol(p, &ps, 16);
	    if (!(p = strtok(NULL, seps)))
                goto token_err;
        }
        rx_iir_flag[device_id] = (uint16_t)strtol(p, &ps, 16);
	if (!(p = strtok(NULL, seps)))
            goto token_err;
        iir_cfg[device_id].num_bands = (uint16_t)strtol(p, &ps, 16);
	
    } else if ((buf[0] == 'B') && ((buf[1] == '1') || (buf[1] == '2') || (buf[1] == '3'))) {
        /* This is the ADRC record we are looking for.  Tokenize it */
        if(buf[1] == '1') device_id=0;
        if(buf[1] == '2') device_id=1;
        if(buf[1] == '3') device_id=2;
        if (!(p = strtok(buf, ",")))
            goto token_err;

        /* Table header */
        table_num = strtol(p + 1, &ps, 10);
        if (!(p = strtok(NULL, seps)))
            goto token_err;

        /* Table description */
        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_flag[device_id] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[0] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[1] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[2] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[3] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[4] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[5] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[6] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;
        adrc_cfg[device_id].adrc_params[7] = (uint16_t)strtol(p, &ps, 16);

        if (!(p = strtok(NULL, seps)))
            goto token_err;

        LOGI("ADRC Filter ADRC FLAG = %02x.", adrc_flag[device_id]);
        LOGI("ADRC Filter COMP THRESHOLD = %02x.", adrc_cfg[device_id].adrc_params[0]);
        LOGI("ADRC Filter COMP SLOPE = %02x.", adrc_cfg[device_id].adrc_params[1]);
        LOGI("ADRC Filter COMP RMS TIME = %02x.", adrc_cfg[device_id].adrc_params[2]);
        LOGI("ADRC Filter COMP ATTACK[0] = %02x.", adrc_cfg[device_id].adrc_params[3]);
        LOGI("ADRC Filter COMP ATTACK[1] = %02x.", adrc_cfg[device_id].adrc_params[4]);
        LOGI("ADRC Filter COMP RELEASE[0] = %02x.", adrc_cfg[device_id].adrc_params[5]);
        LOGI("ADRC Filter COMP RELEASE[1] = %02x.", adrc_cfg[device_id].adrc_params[6]);
        LOGI("ADRC Filter COMP DELAY = %02x.", adrc_cfg[device_id].adrc_params[7]);

    } else if (buf[0] == 'C' && buf[1] == '1') {
        /* This is the EQ record we are looking for.  Tokenize it */
        if (!(p = strtok(buf, ",")))
            goto token_err;

        /* Table header */
        table_num = strtol(p + 1, &ps, 10);
        if (!(p = strtok(NULL, seps)))
            goto token_err;
        /* Table description */
        if (!(p = strtok(NULL, seps)))
            goto token_err;

        eq_flag = (uint16_t)strtol(p, &ps, 16);
        if (!(p = strtok(NULL, seps)))
            goto token_err;
        LOGI("EQ flag = %02x.", eq_flag);

        audioeq = ::dlopen("/system/lib/libaudioeq.so", RTLD_NOW);
        if (audioeq == NULL) {
            LOGE("audioeq library open failure");
            return -1;
        }
        eq_cal = (void *(*) (int32_t, int32_t, int32_t, uint16_t, int32_t, int32_t *, int32_t *, uint16_t *))::dlsym(audioeq, "audioeq_calccoefs");
        memset(&eqalizer, 0, sizeof(eqalizer));
        /* Temp add the bands here */
        eqalizer.bands = 8;
        for (i = 0; i < eqalizer.bands; i++) {

            eq[i].gain = (uint16_t)strtol(p, &ps, 16);

            if (!(p = strtok(NULL, seps)))
                goto token_err;
            eq[i].freq = (uint16_t)strtol(p, &ps, 16);

            if (!(p = strtok(NULL, seps)))
                goto token_err;
            eq[i].type = (uint16_t)strtol(p, &ps, 16);

            if (!(p = strtok(NULL, seps)))
                goto token_err;
            eq[i].qf = (uint16_t)strtol(p, &ps, 16);

            if (!(p = strtok(NULL, seps)))
                goto token_err;
            //LOGI("gain[%d] = %d", i, eq[i].gain);
            //LOGI("freq[%d] = %d", i, eq[i].freq);
            //LOGI("type[%d] = %d", i, eq[i].type);
            //LOGI("  qf[%d] = %d", i, eq[i].qf);
            eq_cal(eq[i].gain, eq[i].freq, 48000, eq[i].type, eq[i].qf, (int32_t*)numerator, (int32_t *)denominator, shift);
            for (j = 0; j < 6; j++) {
                eqalizer.params[ ( i * 6) + j] = numerator[j];
            }
            for (j = 0; j < 4; j++) {
                eqalizer.params[(eqalizer.bands * 6) + (i * 4) + j] = denominator[j];
            }
            eqalizer.params[(eqalizer.bands * 10) + i] = shift[0];
        }
        ::dlclose(audioeq);

        if (ioctl(fd, AUDIO_SET_EQ, &eqalizer) < 0) {
            LOGE("set Equalizer error.");
            return -EIO;
        }
    }
    close(fd);
    return 0;

token_err:
    LOGE("malformatted pcm control buffer");
    return -EINVAL;
}

static int get_audpp_filter(void)
{
    struct stat st;
    char *read_buf;
    char *next_str, *current_str;
    int csvfd;

    LOGI("get_audpp_filter");
    static const char *const path = 
        "/system/etc/AudioFilter.csv";
    csvfd = open(path, O_RDONLY);
    if (csvfd < 0) {
        /* failed to open normal acoustic file ... */
        LOGE("failed to open AUDIO_NORMAL_FILTER %s: %s (%d).",
             path, strerror(errno), errno);
        return -1;
    } else LOGI("open %s success.", path);

    if (fstat(csvfd, &st) < 0) {
        LOGE("failed to stat %s: %s (%d).",
             path, strerror(errno), errno);
        close(csvfd);
        return -1;
    }

    read_buf = (char *) mmap(0, st.st_size,
                    PROT_READ | PROT_WRITE,
                    MAP_PRIVATE,
                    csvfd, 0);
    
    if (read_buf == MAP_FAILED) {
        LOGE("failed to mmap parameters file: %s (%d)",
             strerror(errno), errno);
        close(csvfd);
        return -1;
    }

    current_str = read_buf;

    while (1) {
        int len;
        next_str = strchr(current_str, '\n');
        if (!next_str)
           break;
        len = next_str - current_str;
        *next_str++ = '\0';
        if (check_and_set_audpp_parameters(current_str, len)) {
            LOGI("failed to set audpp parameters, exiting.");
            munmap(read_buf, st.st_size);
	    close(csvfd);
	    return -1;
        }
        current_str = next_str;
    }

    munmap(read_buf, st.st_size);
    close(csvfd);    
    return 0;
}

static int msm72xx_enable_audpp(uint16_t enable_mask, uint32_t device)
{
    int fd;
    int device_id=0;

    if (!audpp_filter_inited) return -EINVAL;

    LOGI("SET DEVICE - %d",device);
    if(device == SND_DEVICE_SPEAKER)
    {
            device_id = 0;
            LOGI("SET DEVICE TO SND_DEVICE_SPEAKER device_id=0 .");
    }
    if(device == SND_DEVICE_HANDSET)
    {
            device_id = 1;
             LOGI("SET DEVICE - SND_DEVICE_HANDSET device_id=1 .");
    }
    if(device == SND_DEVICE_HEADSET)
    {
            device_id = 2;
            LOGI("SET DEVICE - SND_DEVICE_HEADSET device_id=2 .");
    }
    
    fd = open(PCM_CTL_DEVICE, O_RDWR);
    if (fd < 0) {
        LOGE("Cannot open PCM Ctl device");
        return -EPERM;
    }
    if (adrc_flag[device_id] == 0 && (enable_mask & ADRC_ENABLE))
       	enable_mask &= ~ADRC_ENABLE;
    else if(enable_mask & ADRC_ENABLE)
    {
        LOGI("ADRC Filter ADRC FLAG = %02x.", adrc_flag[device_id]);
        LOGI("ADRC Filter COMP THRESHOLD = %02x.", adrc_cfg[device_id].adrc_params[0]);
        LOGI("ADRC Filter COMP SLOPE = %02x.", adrc_cfg[device_id].adrc_params[1]);
        LOGI("ADRC Filter COMP RMS TIME = %02x.", adrc_cfg[device_id].adrc_params[2]);
        LOGI("ADRC Filter COMP ATTACK[0] = %02x.", adrc_cfg[device_id].adrc_params[3]);
        LOGI("ADRC Filter COMP ATTACK[1] = %02x.", adrc_cfg[device_id].adrc_params[4]);
        LOGI("ADRC Filter COMP RELEASE[0] = %02x.", adrc_cfg[device_id].adrc_params[5]);
        LOGI("ADRC Filter COMP RELEASE[1] = %02x.", adrc_cfg[device_id].adrc_params[6]);
        LOGI("ADRC Filter COMP DELAY = %02x.", adrc_cfg[device_id].adrc_params[7]);
         if (ioctl(fd, AUDIO_SET_ADRC, &adrc_cfg[device_id]) < 0)
        {
            LOGE("set rx iir filter error.");
            return -EIO;
        }
    }
    if (eq_flag == 0 && (enable_mask & EQ_ENABLE))
	enable_mask &= ~EQ_ENABLE;
    if (rx_iir_flag[device_id] == 0 && (enable_mask & IIR_ENABLE))
        enable_mask &= ~IIR_ENABLE;
    else if (enable_mask & IIR_ENABLE)
    {
        LOGI("IIR Filter FLAG = %02x.", rx_iir_flag[device_id]);
        LOGI("IIR NUMBER OF BANDS = %02x.", iir_cfg[device_id].num_bands);
        LOGI("IIR Filter N1 = %02x.", iir_cfg[device_id].iir_params[0]);
        LOGI("IIR Filter N2 = %02x.",  iir_cfg[device_id].iir_params[1]);
        LOGI("IIR Filter N3 = %02x.",  iir_cfg[device_id].iir_params[2]);
        LOGI("IIR Filter N4 = %02x.",  iir_cfg[device_id].iir_params[3]);
        LOGI("IIR FILTER M1 = %02x.",  iir_cfg[device_id].iir_params[24]);
        LOGI("IIR FILTER M2 = %02x.", iir_cfg[device_id].iir_params[25]);
        LOGI("IIR FILTER M3 = %02x.",  iir_cfg[device_id].iir_params[26]);
        LOGI("IIR FILTER M4 = %02x.",  iir_cfg[device_id].iir_params[27]);
        LOGI("IIR FILTER M16 = %02x.",  iir_cfg[device_id].iir_params[39]);
        LOGI("IIR FILTER SF1 = %02x.",  iir_cfg[device_id].iir_params[40]);
         if (ioctl(fd, AUDIO_SET_RX_IIR, &iir_cfg[device_id]) < 0)
        {
            LOGE("set rx iir filter error.");
            return -EIO;
        }
    }

    LOGE("msm72xx_enable_audpp: 0x%04x", enable_mask);
    if (ioctl(fd, AUDIO_ENABLE_AUDPP, &enable_mask) < 0) {
        LOGE("enable audpp error");
        close(fd);
        return -EPERM;
    }
    
    close(fd);
    return 0;
}

static unsigned calculate_audpre_table_index(unsigned index)
{
    switch (index) {
        case 48000:    return SAMP_RATE_INDX_48000;
        case 44100:    return SAMP_RATE_INDX_44100;
        case 32000:    return SAMP_RATE_INDX_32000;
        case 24000:    return SAMP_RATE_INDX_24000;
        case 22050:    return SAMP_RATE_INDX_22050;
        case 16000:    return SAMP_RATE_INDX_16000;
        case 12000:    return SAMP_RATE_INDX_12000;
        case 11025:    return SAMP_RATE_INDX_11025;
        case 8000:    return SAMP_RATE_INDX_8000;
        default:     return -1;
    }
}

size_t AudioHardware::getInputBufferSize(uint32_t sampleRate, int format, int channelCount)
{
    if (checkInputSampleRate(sampleRate) != NO_ERROR) {
        LOGW("getInputBufferSize bad sampling rate: %d", sampleRate);
        return 0;
    }

    if (channelCount < 1 || channelCount > 2) {
        LOGW("getInputBufferSize bad channel count: %d", channelCount);
        return 0;
    }

    return 2048*channelCount;
}

#ifdef SURF8K
static status_t set_volume_rpc(uint32_t device,
                               uint32_t method,
                               uint32_t v)
{
    int fd;
    int volume = 0;

    if (device != SND_DEVICE_CURRENT) {
         return NO_ERROR;
    }

    //Audio driver expects volume in the range 20-100
    v *= 20;
    if(method == SND_METHOD_MASTERVOL) {
        fd = open("/dev/msm_audio_dev_ctrl", O_RDWR);
        if (fd < 0) {
            LOGE("Cannot open msm_audio_dev_ctrl device");
            return -1;
        }
        LOGE("Setting device volume to %d", v);
        if (ioctl(fd, AUDIO_SET_VOLUME, &v)) {
            LOGE("Failed to set device volume");
            close(fd);
            return -1;
        }
        close(fd);
    }
    else if(method == SND_METHOD_VOICE) {

        if(fd_voice_device == -1) {
            LOGE("Invalid voice device.Not attempting to set stream volume on voice device");
            return -1;
        }
        if(ioctl(fd_voice_device,AUDIO_SET_VOLUME,&v)) {
            LOGE("Cannot set stream volume on voice device");
            return -1;
        }
    }
    return NO_ERROR;
}
#endif

#ifndef SURF8K
static status_t set_volume_rpc(int m7xsnddriverfd, uint32_t device,
                               uint32_t method,
                               uint32_t v)
{
    
    LOGE("Setting in-call volume to %d (available range is 0 to 5)\n", v);

#if LOG_SND_RPC
    LOGE("rpc_snd_set_volume(%d, %d, %d)\n", device, method, v);
#endif

    if (device == -1UL) return NO_ERROR;

    if (m7xsnddriverfd < 0) {
        LOGE("Can not open snd device");
        return -EPERM;
    }
    struct msm_snd_volume_config args;
    args.device = device;
    args.method = method;
    args.volume = v;

    if (ioctl(m7xsnddriverfd, SND_SET_VOLUME, &args) < 0) {
        LOGE("snd_set_volume error.");
        return -EIO;
    }
    return NO_ERROR;
}
#endif

status_t AudioHardware::setVoiceVolume(float v)
{
    if (v < 0.0) {
        LOGW("setVoiceVolume(%f) under 0.0, assuming 0.0\n", v);
        v = 0.0;
    } else if (v > 1.0) {
        LOGW("setVoiceVolume(%f) over 1.0, assuming 1.0\n", v);
        v = 1.0;
    }

#ifdef SURF8K
    // 8K supports volume range from 20 - 100.
    int vol = lrint(v * 5.0);
    LOGD("setVoiceVolume(%f)\n", v);
    LOGI("Setting in-call volume to %d (available range is 0 to 5)\n", vol);

    set_volume_rpc(SND_DEVICE_CURRENT, SND_METHOD_VOICE, vol);
#else

    // 7K supports volume range from 1 - 7 (Maximum is set to 7)
    int vol = lrint(v * 7.0);
    LOGD("setVoiceVolume(%f)\n", v);
    LOGI("Setting in-call volume to %d (available range is 0 to 7)\n", vol);

    // TTY supports only 1 volume level while operating in FULL or VCO mode
    if (mEnableTTYVoiceLevel)
    {
        vol = 1;
        LOGI("For TTY device in FULL or VCO mode, the volume level is set to :%d \n", vol);
    }

    set_volume_rpc(m7xsnddriverfd, SND_DEVICE_CURRENT, SND_METHOD_VOICE, vol);
#endif
    return NO_ERROR;
}

status_t AudioHardware::setMasterVolume(float v)
{
    Mutex::Autolock lock(mLock);

#ifdef SURF8K

    int vol = ceil(v * 5.0);
    LOGE("Set master volume to %d.\n", vol);

    set_volume_rpc(SND_DEVICE_CURRENT,SND_METHOD_MASTERVOL, vol);
#else

    // Volume level for 7K is from 1 - 7
    int vol = ceil(v * 7.0);
    LOGE("Set master volume to %d.\n", vol);

    set_volume_rpc(m7xsnddriverfd, SND_DEVICE_HANDSET, SND_METHOD_VOICE, vol);
    set_volume_rpc(m7xsnddriverfd, SND_DEVICE_SPEAKER, SND_METHOD_VOICE, vol);
    set_volume_rpc(m7xsnddriverfd, SND_DEVICE_BT,      SND_METHOD_VOICE, vol);
    set_volume_rpc(m7xsnddriverfd, SND_DEVICE_HEADSET, SND_METHOD_VOICE, vol);
#endif
    // We return an error code here to let the audioflinger do in-software
    // volume on top of the maximum volume that we set through the SND API.
    // return error - software mixer will handle it
    return -1;
}

static status_t do_route_audio_rpc(int m7xsnddriverfd, uint32_t device,
                                   bool ear_mute, bool mic_mute)
{

#if LOG_SND_RPC
    LOGE("rpc_snd_set_device(%d, %d, %d)\n", device, ear_mute, mic_mute);
#endif


// If AudioV2 is supported, then route voice call / enable audio devices
#if AUDIOV2

    // if the device is FM radio
    if (device == SND_DEVICE_FMRADIO_RX)
    {
       // Disable earpiece and MIC device
       ioctl(fd_audio_devctl, AUDIO_DISABLE_SND_DEVICE, &dev_list.list[0].dev_id);
       ioctl(fd_audio_devctl, AUDIO_DISABLE_SND_DEVICE, &dev_list.list[1].dev_id);

       LOGI("Enabling FM Radio Device /n");
       // Enable FM radio device
       ioctl(fd_audio_devctl, AUDIO_ENABLE_SND_DEVICE, &dev_list.list[2].dev_id); // FM radio device

       return NO_ERROR;
    }

    // Voice call is connected
    if (ear_mute == false) {
      // Enable the MIC and Earpiece for the Voicecall processing
      if (VoiceDeviceIsEnabled == false)
      {
        ioctl(fd_audio_devctl, AUDIO_ENABLE_SND_DEVICE, &dev_list.list[0].dev_id);
        ioctl(fd_audio_devctl, AUDIO_ENABLE_SND_DEVICE, &dev_list.list[1].dev_id);
        VoiceDeviceIsEnabled = true;
      }
    }
    // Voice call is disconnected
    else if (ear_mute == true)
    {
       // Disable the devices
       if (VoiceDeviceIsEnabled == true)
       {
         ioctl(fd_audio_devctl, AUDIO_DISABLE_SND_DEVICE, &dev_list.list[0].dev_id);
         ioctl(fd_audio_devctl, AUDIO_DISABLE_SND_DEVICE, &dev_list.list[1].dev_id);
         VoiceDeviceIsEnabled = false;
       }
       // This is mMode not in call and requesting for ear piece route.
       // for now, the FM radio is the only request sequence. Hence disabling FM radio device.
       else
       {
         // Disable the FM radio device
         ioctl(fd_audio_devctl, AUDIO_DISABLE_SND_DEVICE, &dev_list.list[2].dev_id);
       }
    }
    else
    {
       LOGE("Unknown route combination (%d, %d, %d)\n", device, ear_mute, mic_mute);
       return -EINVAL;
    }

    return NO_ERROR;
#endif

    if (device == -1UL)
        return NO_ERROR;

    if (m7xsnddriverfd < 0) {
        LOGE("Can not open snd device");
        return -EPERM;
    }

    struct msm_snd_device_config args;
    args.device = device;
    args.ear_mute = ear_mute ? SND_MUTE_MUTED : SND_MUTE_UNMUTED;
    if((device != SND_DEVICE_CURRENT) && (!mic_mute)) {
        //Explicitly mute the mic to release DSP resources
        args.mic_mute = SND_MUTE_MUTED;
        if (ioctl(m7xsnddriverfd, SND_SET_DEVICE, &args) < 0) {
            LOGE("snd_set_device error.");
            return -EIO;
        }
    }
    args.mic_mute = mic_mute ? SND_MUTE_MUTED : SND_MUTE_UNMUTED;
    if (ioctl(m7xsnddriverfd, SND_SET_DEVICE, &args) < 0) {
        LOGE("snd_set_device error.");
        return -EIO;
    }

    return NO_ERROR;
}

#ifdef SURF8K
static status_t do_route_audio_dev_ctrl(uint32_t device,
                                        bool inCall, bool mic_mute)
{
    int fd = 0,cur_rx_device = 0,cur_tx_device = 0;
    bool isNewCall = 0;

    if (inCall == true && fd_voice_device == -1) {
        fd_voice_device = open("/dev/msm_voice", O_RDWR);
        isNewCall = 1;
        if (fd_voice_device < 0) {
            LOGE("Cannot open msm_voice device\n");
            fd_voice_device = -1;
            return -1;
        }
        LOGE("Opened msm_voice for voice call\n");
    }
    else if (inCall == false && fd_voice_device >= 0) {
        close(fd_voice_device);
        fd_voice_device = -1;
        LOGE("Closed msm_voice after voice call\n");
    }

    LOGE("Switching audio device to ");
    if (device == SND_DEVICE_HEADSET) {
        cur_rx_device = HEADSET_SPKR_STEREO;
        cur_tx_device = HEADSET_MIC;
        LOGE("stereo headset\n");
    }
    else if (device == SND_DEVICE_BT) {
        cur_rx_device = BT_SCO_SPKR;
        cur_tx_device = BT_SCO_MIC;
        LOGE("bt headset\n");
    }
    else if (device == SND_DEVICE_HANDSET) {
        cur_rx_device = HANDSET_SPKR;
        cur_tx_device = HANDSET_MIC;
        LOGE("handset\n");
    }
    else if (device == SND_DEVICE_SPEAKER) {
        cur_rx_device = SPKR_PHONE_STEREO;
        cur_tx_device = SPKR_PHONE_MIC;
        LOGE("speakerphone\n");
    }
    else if (device == SND_DEVICE_HEADSET_AND_SPEAKER) {
        cur_rx_device = HEADSET_MONO_PLUS_SPKR_STEREO_RX;
        cur_tx_device = HEADSET_MIC;
        LOGE("stereo headset and stereo speaker\n");
    }
    else if (device == SND_DEVICE_TTY_HEADSET) {
        cur_rx_device = TTY_HEADSET_SPKR;
        cur_tx_device = TTY_HEADSET_MIC;
        LOGE("TTY headset in FULL mode\n");
    }
    else if (device == SND_DEVICE_TTY_VCO) {
        cur_rx_device = TTY_HEADSET_SPKR;
        cur_tx_device = HANDSET_MIC;
        LOGE("TTY headset in VCO mode\n");
    }
    else if (device == SND_DEVICE_TTY_HCO) {
        cur_rx_device = HANDSET_SPKR;
        cur_tx_device = TTY_HEADSET_MIC;
        LOGE("TTY headset in HCO mode\n");
    }
    else if (device == SND_DEVICE_CURRENT) {
        LOGE("current device\n");
    }
    else {
        return -1;
    }
    fd = open("/dev/msm_audio_dev_ctrl", O_RDWR);
    if (fd < 0) {
        LOGE("Cannot open msm_audio_dev_ctrl\n");
        return -1;
    }

    // switch rx device
    LOGE("Switching rx device");
    if (device != SND_DEVICE_CURRENT && ioctl(fd, AUDIO_SWITCH_DEVICE, &cur_rx_device)) {
        LOGE("Cannot switch rx audio device\n");
        close(fd);
        return -1;
    }

    //switching tx device
    LOGE("Switching tx device");
    if (device != SND_DEVICE_CURRENT && ioctl(fd, AUDIO_SWITCH_DEVICE, &cur_tx_device)) {
        LOGE("Cannot switch tx audio device\n");
        close(fd);
        return -1;
    }

    struct msm_mute_info minfo;
    minfo.mute = mic_mute;
    minfo.path = 1; //TX

    // mute/unmute tx device
    // Call device mute during start of a voice call
     if(isNewCall) {
        if (ioctl(fd, AUDIO_SET_MUTE, &minfo)) {
            LOGE("Cannot mute/unmute tx device\n");
            close(fd);
            return -1;
        }
     }
     // Call voice stream mute during user mute/unmute action from android ui
     else if(fd_voice_device != -1){
        if (ioctl(fd_voice_device, AUDIO_SET_MUTE, &minfo)) {
            LOGE("Cannot mute/unmute voice tx device");
            close(fd);
            return -1;
        }
     }
    close(fd);
    return NO_ERROR;
}
#endif

// always call with mutex held
status_t AudioHardware::doAudioRouteOrMute(uint32_t device)
{
#if !defined(SURF) && !defined(SURF8K)
    if (device == SND_DEVICE_BT) {
        if (mBluetoothId) {
            device = mBluetoothId;
        } else if (!mBluetoothNrec) {
            device = SND_DEVICE_BT_EC_OFF;
        }
    }
#endif
#ifndef SURF8K
    return do_route_audio_rpc(m7xsnddriverfd, device, mMode != AudioSystem::MODE_IN_CALL, ((device==SND_DEVICE_CURRENT) ? mMicMute : 0));
#else
    return do_route_audio_dev_ctrl(device, mMode == AudioSystem::MODE_IN_CALL, mMicMute);
#endif
}

static int count_bits(uint32_t vector)
{
    int bits;
    for (bits = 0; vector; bits++) {
        vector &= vector - 1;
    }
    return bits;
}

status_t AudioHardware::doRouting()
{
    Mutex::Autolock lock(mLock);
    uint32_t routes = mRoutes[mMode];
    LOGE("Requested route: %d", routes);
    if (count_bits(routes) > 1) {
        if (routes !=
                (AudioSystem::ROUTE_HEADSET | AudioSystem::ROUTE_SPEAKER)) {
            LOGW("Hardware does not support requested route combination (%#X),"
                 " picking closest possible route...", routes);
        }
    }

    // Control volume level if its a TTY device in FULL or VCO mode
    if ((routes & AudioSystem::ROUTE_TTY_DEVICE_FULL) ||
	 (routes & AudioSystem::ROUTE_TTY_DEVICE_VCO)) {
        mEnableTTYVoiceLevel = true;
    }
    else {
        mEnableTTYVoiceLevel = false;
    }

    status_t ret = NO_ERROR;
    if (routes & AudioSystem::ROUTE_BLUETOOTH_SCO) {
        LOGE("Routing audio to Bluetooth PCM\n");
        ret = doAudioRouteOrMute(SND_DEVICE_BT);
        msm72xx_enable_audpp(ADRC_DISABLE | EQ_DISABLE | RX_IIR_DISABLE, SND_DEVICE_BT);
    } else if ((routes & AudioSystem::ROUTE_HEADSET) &&
               (routes & AudioSystem::ROUTE_SPEAKER)) {
        LOGE("Routing audio to Wired Headset and Speaker\n");
        ret = doAudioRouteOrMute(SND_DEVICE_HEADSET_AND_SPEAKER);
        msm72xx_enable_audpp(ADRC_ENABLE | EQ_ENABLE | IIR_ENABLE, SND_DEVICE_HEADSET_AND_SPEAKER);
    } else if (routes & AudioSystem::ROUTE_HEADSET) {
        LOGE("Routing audio to Wired Headset\n");
        ret = doAudioRouteOrMute(SND_DEVICE_HEADSET);
        msm72xx_enable_audpp(ADRC_DISABLE | EQ_DISABLE | RX_IIR_DISABLE, SND_DEVICE_HEADSET);
    } else if (routes & AudioSystem::ROUTE_EARPIECE) {
        LOGE("Routing audio to Handset\n");
        ret = doAudioRouteOrMute(SND_DEVICE_HANDSET);
        msm72xx_enable_audpp(ADRC_DISABLE | EQ_DISABLE | RX_IIR_DISABLE, SND_DEVICE_HANDSET);
    } else if (routes & AudioSystem::ROUTE_SPEAKER) {
        LOGE("Routing audio to Speakerphone\n");
        ret = doAudioRouteOrMute(SND_DEVICE_SPEAKER);
        msm72xx_enable_audpp(ADRC_ENABLE | EQ_ENABLE | IIR_ENABLE, SND_DEVICE_SPEAKER);
    } else if (routes & AudioSystem::ROUTE_DUALMIC_HANDSET) {
        LOGE("Routing audio to handset with DualMike enabled\n");
        ret = doAudioRouteOrMute(SND_DEVICE_IN_S_SADC_OUT_HANDSET);
        msm72xx_enable_audpp(ADRC_ENABLE | EQ_ENABLE | IIR_ENABLE, SND_DEVICE_IN_S_SADC_OUT_HANDSET);
    } else if (routes & AudioSystem::ROUTE_DUALMIC_SPEAKER) {
        LOGE("Routing audio to Speakerphone with DualMike enabled\n");
        ret = doAudioRouteOrMute(SND_DEVICE_IN_S_SADC_OUT_SPEAKER_PHONE);
        msm72xx_enable_audpp(ADRC_ENABLE | EQ_ENABLE | IIR_ENABLE, SND_DEVICE_IN_S_SADC_OUT_SPEAKER_PHONE);
    } else if (routes & AudioSystem::ROUTE_TTY_DEVICE_FULL) {
        LOGE("Routing audio to TTY device in FULL mode\n");
        ret = doAudioRouteOrMute(SND_DEVICE_TTY_HEADSET);
        msm72xx_enable_audpp(ADRC_DISABLE | EQ_DISABLE | RX_IIR_DISABLE, SND_DEVICE_TTY_HEADSET);
    } else if (routes & AudioSystem::ROUTE_TTY_DEVICE_HCO) {
        LOGE("Routing audio to TTY device in HCO mode\n");
        ret = doAudioRouteOrMute(SND_DEVICE_TTY_HCO);
        msm72xx_enable_audpp(ADRC_DISABLE | EQ_DISABLE | RX_IIR_DISABLE, SND_DEVICE_TTY_HCO);
    } else if (routes & AudioSystem::ROUTE_TTY_DEVICE_VCO) {
        LOGE("Routing audio to TTY device in VCO mode\n");
        ret = doAudioRouteOrMute(SND_DEVICE_TTY_VCO);
        msm72xx_enable_audpp(ADRC_DISABLE | EQ_DISABLE | RX_IIR_DISABLE, SND_DEVICE_TTY_VCO);
    } else if (routes & AudioSystem::ROUTE_FMRADIO) { // FM radio
#ifdef AUDIOV2
        LOGE("Routing audio to FM Radio Rx device \n");
        ret = doAudioRouteOrMute(SND_DEVICE_FMRADIO_RX);
#endif
    } else {
        LOGI("Cannot route audio to unknown device\n");
    }

    return ret;
}

status_t AudioHardware::checkMicMute()
{
    Mutex::Autolock lock(mLock);
    if (mMode != AudioSystem::MODE_IN_CALL) {
        setMicMute_nosync(true);
    }
    
    return NO_ERROR;
}

status_t AudioHardware::dumpInternals(int fd, const Vector<String16>& args)
{
    const size_t SIZE = 256;
    char buffer[SIZE];
    String8 result;
    result.append("AudioHardware::dumpInternals\n");
    snprintf(buffer, SIZE, "\tmInit: %s\n", mInit? "true": "false");
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmMicMute: %s\n", mMicMute? "true": "false");
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmBluetoothNrec: %s\n", mBluetoothNrec? "true": "false");
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmBluetoothId: %d\n", mBluetoothId);
    result.append(buffer);
    ::write(fd, result.string(), result.size());
    return NO_ERROR;
}

status_t AudioHardware::dump(int fd, const Vector<String16>& args)
{
    dumpInternals(fd, args);
    if (mInput) {
        mInput->dump(fd, args);
    }
    if (mOutput) {
        mOutput->dump(fd, args);
    }
    return NO_ERROR;
}

status_t AudioHardware::checkInputSampleRate(uint32_t sampleRate)
{
    for (uint32_t i = 0; i < sizeof(inputSamplingRates)/sizeof(uint32_t); i++) {
        if (sampleRate == inputSamplingRates[i]) {
            return NO_ERROR;
        } 
    }
    return BAD_VALUE;
}

// ----------------------------------------------------------------------------

AudioHardware::AudioStreamOutMSM72xx::AudioStreamOutMSM72xx() :
    mHardware(0), mFd(-1), mStartCount(0), mRetryCount(0)
{
}

status_t AudioHardware::AudioStreamOutMSM72xx::set(
        AudioHardware* hw, int format, int channels, uint32_t rate)
{
    // fix up defaults
    if (format == 0) format = AudioSystem::PCM_16_BIT;
    if (channels == 0) channels = channelCount();
    if (rate == 0) rate = sampleRate();

    // check values
    if ((format != AudioSystem::PCM_16_BIT) ||
            (channels != channelCount()) ||
            (rate != sampleRate()))
        return BAD_VALUE;

    mHardware = hw;

    return NO_ERROR;
}

AudioHardware::AudioStreamOutMSM72xx::~AudioStreamOutMSM72xx()
{
        if (mFd > 0) close(mFd);
    mHardware->closeOutputStream(this);
}

// Open PCM driver and make it ready for rendering. This reduces latency
// at rendering time and hence write blocked error reduced.
status_t AudioHardware::AudioStreamOutMSM72xx::Open()
{
    status_t status = NO_INIT;

    if (mStandby) {

        // open driver
        LOGV("open driver");

#ifdef AUDIOV2
        status = ::open(PCM_DEC_DEVICE, O_WRONLY);
#else
        status = ::open(PCM_OUT_DEVICE, O_RDWR);
#endif
        if (status < 0) {
            LOGE("Cannot open pcm device for write");
            goto Error;
        }
        mFd = status;

        // configuration
        LOGV("get config");
        struct msm_audio_config config;
        status = ioctl(mFd, AUDIO_GET_CONFIG, &config);
        if (status < 0) {
            LOGE("Cannot read config");
            goto Error;
        }

        LOGV("set config");
        config.channel_count = channelCount();
        config.sample_rate = sampleRate();
        config.buffer_size = bufferSize();
        config.buffer_count = 2;
        config.type = CODEC_TYPE_PCM;
        status = ioctl(mFd, AUDIO_SET_CONFIG, &config);
        if (status < 0) {
            LOGE("Cannot set config");
            goto Error;
        }

        LOGV("buffer_size: %u", config.buffer_size);
        LOGV("buffer_count: %u", config.buffer_count);
        LOGV("channel_count: %u", config.channel_count);
        LOGV("sample_rate: %u", config.sample_rate);

        // fill 2 buffers before AUDIO_START
#ifndef SURF8K 
        mStartCount = AUDIO_HW_NUM_OUT_BUF;
#else
        ioctl(mFd, AUDIO_START, 0);
#endif
        mStandby = false;
    }

    return 0;

Error:
    if (mFd > 0) {
        ::close(mFd);
        mFd = -1;
    }

    return status;
}

ssize_t AudioHardware::AudioStreamOutMSM72xx::write(const void* buffer, size_t bytes)
{
    // LOGE("AudioStreamOutMSM72xx::write(%p, %u)", buffer, bytes);
    size_t count = bytes;
    const uint8_t* p = static_cast<const uint8_t*>(buffer);


    while (count) {
        ssize_t written = ::write(mFd, p, count);
        if (written >= 0) {
            count -= written;
            p += written;
        } else {
            if (errno != EAGAIN) return written;
            mRetryCount++;
            LOGW("EAGAIN - retry");
        }
    }

    // start audio after we fill 2 buffers
#ifndef SURF8K 
    if (mStartCount) {
        if (--mStartCount == 0) {
#ifdef AUDIOV2
            if (fd_audio_devctl > 0) {
               ioctl(fd_audio_devctl, AUDIO_ENABLE_SND_DEVICE, &dev_list.list[0].dev_id);
            }
            else
            {
               LOGE("Earpiece not enabled and hence cannot hear audio");
            }
#endif
            ioctl(mFd, AUDIO_START, 0);
        }
    }
#endif
    return bytes;
}

status_t AudioHardware::AudioStreamOutMSM72xx::standby()
{
    status_t status = NO_ERROR;
    if (!mStandby && mFd > 0) {
        ::close(mFd);
        mFd = -1;
#ifdef AUDIOV2
        // Disable the Eapiece device, if there is nothing to render.
       ioctl(fd_audio_devctl, AUDIO_DISABLE_SND_DEVICE, &dev_list.list[0].dev_id);
#endif
    }
    mStandby = true;
    return status;
}



status_t AudioHardware::AudioStreamOutMSM72xx::dump(int fd, const Vector<String16>& args)
{
    const size_t SIZE = 256;
    char buffer[SIZE];
    String8 result;
    result.append("AudioStreamOutMSM72xx::dump\n");
    snprintf(buffer, SIZE, "\tsample rate: %d\n", sampleRate());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tbuffer size: %d\n", bufferSize());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tchannel count: %d\n", channelCount());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tformat: %d\n", format());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmHardware: %p\n", mHardware);
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmFd: %d\n", mFd);
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmStartCount: %d\n", mStartCount);
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmRetryCount: %d\n", mRetryCount);
    result.append(buffer);
    ::write(fd, result.string(), result.size());
    return NO_ERROR;
}

bool AudioHardware::AudioStreamOutMSM72xx::checkStandby()
{
    return mStandby;
}

// ----------------------------------------------------------------------------

AudioHardware::AudioStreamInMSM72xx::AudioStreamInMSM72xx() :
    mHardware(0), mFd(-1), mState(AUDIO_INPUT_CLOSED), mRetryCount(0),
    mFormat(AUDIO_HW_IN_FORMAT), mChannelCount(AUDIO_HW_IN_CHANNELS), 
    mSampleRate(AUDIO_HW_IN_SAMPLERATE), mInputSource(-1), mBufferSize(AUDIO_HW_IN_BUFFERSIZE),
    mAcoustics((AudioSystem::audio_in_acoustics)0)
{
}

status_t AudioHardware::AudioStreamInMSM72xx::set(
        AudioHardware* hw, int inputSource, int format, int channelCount, uint32_t sampleRate, AudioSystem::audio_in_acoustics acoustic_flags)
{
    LOGV("AudioStreamInMSM72xx::set(%d, %d, %u)", format, channelCount, sampleRate);
    if (mFd >= 0) { 
        LOGE("Audio record already open");
        return -EPERM;
    }

    struct msm_audio_config config;
    struct msm_audio_voicememo_config gcfg;
    memset(&gcfg,0,sizeof(gcfg));

    status_t status = 0;

    mFormat = format;
	  mInputSource = inputSource;

    if (mFormat == AudioSystem::PCM_16_BIT) {
    // open audio input device
      status = ::open(PCM_IN_DEVICE, O_RDWR);
    if (status < 0) {
        LOGE("Cannot open pcm device for read");
        goto Error;
    }
    mFd = status;

    // configuration
    LOGV("get config");

    status = ioctl(mFd, AUDIO_GET_CONFIG, &config);
    if (status < 0) {
        LOGE("Cannot read config");
        goto Error;
    }

    LOGV("set config");
    config.channel_count = channelCount;
    config.sample_rate = sampleRate;
    config.buffer_size = bufferSize();
    config.buffer_count = 2;
    config.type = CODEC_TYPE_PCM;
    status = ioctl(mFd, AUDIO_SET_CONFIG, &config);
    if (status < 0) {
        LOGE("Cannot set config");
        goto Error;
    }

    LOGV("confirm config");
    status = ioctl(mFd, AUDIO_GET_CONFIG, &config);
    if (status < 0) {
        LOGE("Cannot read config");
        goto Error;
    }
      LOGV("buffer_size: %u", config.buffer_size);
      LOGV("buffer_count: %u", config.buffer_count);
      LOGV("channel_count: %u", config.channel_count);
      LOGV("sample_rate: %u", config.sample_rate);

      mChannelCount = config.channel_count;
      mSampleRate = config.sample_rate;
      mBufferSize = config.buffer_size;
    }
    else if ( (mFormat == AudioSystem::FORMAT_AMR_IETF) ||
              (mFormat == AudioSystem::FORMAT_EVRC) ||
              (mFormat == AudioSystem::FORMAT_QCELP))
    {
      LOGE("The voicememo driver that is configured for codec %d", mFormat);

#ifndef SURF8K
      // open vocie memo input device
      status = ::open(VOICE_MEMO_DEVICE, O_RDWR);
      if (status < 0) {
          LOGE("Cannot open Voice Memo device for read");
          goto Error;
      }
#else
      LOGE("Voicememo driver is not supported on 8K. Hence returning error");
      status = -1;
      goto Error;
#endif
      mFd = status;

      /* Config param */
      if(ioctl(mFd, AUDIO_GET_CONFIG, &config))
      {
        LOGE(" Error getting buf config param AUDIO_GET_CONFIG \n");
        goto  Error;
      }

      LOGE("The Config buffer size is %d", config.buffer_size);
      LOGE("The Config buffer count is %d", config.buffer_count);
      LOGE("The Config Channel count is %d", config.channel_count);
      LOGE("The Config Sample rate is %d", config.sample_rate);

      mChannelCount = config.channel_count;
      mSampleRate = config.sample_rate;

      // setting the values that we want
      switch(mInputSource)
      {
        case AudioRecord::MIC_INPUT:
        case AudioRecord::VOICE_UPLINK_INPUT:
          gcfg.rec_type = RPC_VOC_REC_REVERSE; // (RPC_VOC_REC_REVERSE only)
          break;

        case AudioRecord::VOICE_DOWNLINK_INPUT:
          gcfg.rec_type = RPC_VOC_REC_FORWARD; // (RPC_VOC_REC_FORWARD only)
          break;

        case AudioRecord::VOICE_CALL_INPUT:
          gcfg.rec_type = RPC_VOC_REC_BOTH; // (RPC_VOC_REC_BOTH)
          break;

        default:
          break;
      }

      gcfg.rec_interval_ms = 0; // AV sync
      gcfg.auto_stop_ms = 0;

      switch (mFormat)
      {
        case AudioSystem::FORMAT_AMR_IETF:
        {
          gcfg.capability = RPC_VOC_CAP_AMR; // RPC_VOC_CAP_AMR (64)
          gcfg.max_rate = RPC_VOC_AMR_RATE_1220; // Max rate (Fixed frame)
          gcfg.min_rate = RPC_VOC_AMR_RATE_1220; // Min rate (Fixed frame length)
          gcfg.frame_format = RPC_VOC_PB_AMR; // RPC_VOC_PB_AMR
          mBufferSize = 1280;
          break;
        }

        case AudioSystem::FORMAT_EVRC:
        {
          gcfg.capability = RPC_VOC_CAP_IS127;
          gcfg.max_rate = RPC_VOC_1_RATE; // Max rate (Fixed frame)
          gcfg.min_rate = RPC_VOC_1_RATE; // Min rate (Fixed frame length)
          gcfg.frame_format = RPC_VOC_PB_NATIVE_QCP;
          mBufferSize = 1150;
          break;
        }

        case AudioSystem::FORMAT_QCELP:
        {
          gcfg.capability = RPC_VOC_CAP_IS733; // RPC_VOC_CAP_AMR (64)
          gcfg.max_rate = RPC_VOC_1_RATE; // Max rate (Fixed frame)
          gcfg.min_rate = RPC_VOC_1_RATE; // Min rate (Fixed frame length)
          gcfg.frame_format = RPC_VOC_PB_NATIVE_QCP;
          mBufferSize = 1050;
          break;
        }

        default:
        break;
      }

      gcfg.dtx_enable = 0;
      gcfg.data_req_ms = 200;

      /* Set Via  config param */
      if (ioctl(mFd, AUDIO_SET_VOICEMEMO_CONFIG, &gcfg))
      {
        LOGE("Error: AUDIO_SET_VOICEMEMO_CONFIG failed\n");
        goto  Error;
      }

      if (ioctl(mFd, AUDIO_GET_VOICEMEMO_CONFIG, &gcfg))
      {
        LOGE("Error: AUDIO_GET_VOICEMEMO_CONFIG failed\n");
        goto  Error;
      }

      LOGE("After set rec_type = 0x%8x\n",gcfg.rec_type);
      LOGE("After set rec_interval_ms = 0x%8x\n",gcfg.rec_interval_ms);
      LOGE("After set auto_stop_ms = 0x%8x\n",gcfg.auto_stop_ms);
      LOGE("After set capability = 0x%8x\n",gcfg.capability);
      LOGE("After set max_rate = 0x%8x\n",gcfg.max_rate);
      LOGE("After set min_rate = 0x%8x\n",gcfg.min_rate);
      LOGE("After set frame_format = 0x%8x\n",gcfg.frame_format);
      LOGE("After set dtx_enable = 0x%8x\n",gcfg.dtx_enable);
      LOGE("After set data_req_ms = 0x%8x\n",gcfg.data_req_ms);
    }

    mHardware = hw;
    mState = AUDIO_INPUT_OPENED;
    return NO_ERROR;

Error:
    if (mFd > 0) {
        ::close(mFd);
        mFd = -1;
    }
    return status;
}

AudioHardware::AudioStreamInMSM72xx::~AudioStreamInMSM72xx()
{
    LOGV("AudioHardware::closeRecord");
    if (mHardware) {
        standby();
        mHardware->closeInputStream(this);
    }
}

ssize_t AudioHardware::AudioStreamInMSM72xx::read( void* buffer, ssize_t bytes)
{
    LOGV("AudioStreamInMSM72xx::read(%p, %u)", buffer, bytes);
    if (!mHardware) return -1;

    size_t count = bytes;
    uint8_t* p = static_cast<uint8_t*>(buffer);

    if (mState < AUDIO_INPUT_OPENED) {
        Mutex::Autolock lock(mHardware->mLock);
        if (set(mHardware, mInputSource, mFormat, mChannelCount, mSampleRate, mAcoustics) != NO_ERROR) {
            return -1;
        }
    }

    if (mState < AUDIO_INPUT_STARTED) {
        if (ioctl(mFd, AUDIO_START, 0)) {
            LOGE("Error starting record");
            return -1;
        }
        mState = AUDIO_INPUT_STARTED;
        mFirstread = false;
    }

    if (mFormat == AudioSystem::FORMAT_AMR_IETF)
    {
      if (bytes < 320) // This is the minimum buffer size that needs to be passed to kernel driver.
      {
        LOGI("Error, the buffer size passed is not compatible %d", bytes);
        return -1;
      }
    }
    else if (mFormat == AudioSystem::FORMAT_EVRC)
    {
      if (bytes < 230)
      {
        LOGI("Error, the buffer size passed is not compatible %d", bytes);
        return -1;
      }
    }
    else if (mFormat == AudioSystem::FORMAT_QCELP)
    {
      if (bytes < 350)
      {
        LOGI("Error, the buffer size passed is not compatible %d", bytes);
        return -1;
      }
    }

    // Resetting the bytes value, to return the appropriate read value
    bytes = 0;

    while (count) {
        ssize_t bytesRead = ::read(mFd, p, count);
        if (bytesRead >= 0) {
          LOGV("Number of Bytes read = %d", bytesRead);
            count -= bytesRead;
            p += bytesRead;
          bytes += bytesRead;
          LOGV("Total Number of Bytes read = %d", bytes);

          if  ( (!mFirstread) &&
                (mFormat != AudioSystem::PCM_16_BIT))
          {
              mFirstread = true;
              break;
          }

          // Ensure that the minimum buffer that can be sent is checked for 320 bytes
          if ((mFormat == AudioSystem::FORMAT_AMR_IETF) && (count < 320))
          {
            LOGI("The buffer passed to driver for read %d, is less than the min 320 bytes, breaking loop", count);
            break;
          }
          else if ((mFormat == AudioSystem::FORMAT_EVRC) && (count < 230))
          {
            LOGI("The buffer passed to driver for read %d, is less than the min 230 bytes, breaking loop", count);
            break;
          }
          else if ((mFormat == AudioSystem::FORMAT_QCELP) && (count < 350))
          {
            LOGI("The buffer passed to driver for read %d, is less than the min 350 bytes, breaking loop", count);
            break;
          }
        } else {
            if (errno != EAGAIN) return bytesRead;
            mRetryCount++;
            LOGW("EAGAIN - retrying");
        }
    }
    return bytes;
}

status_t AudioHardware::AudioStreamInMSM72xx::standby()
{
    if (!mHardware) return -1;
    if (mState > AUDIO_INPUT_CLOSED) {
        if (mFd > 0) {
            ::close(mFd);
            mFd = -1;
        }
        mState = AUDIO_INPUT_CLOSED;
    }
    return NO_ERROR;
} 

status_t AudioHardware::AudioStreamInMSM72xx::dump(int fd, const Vector<String16>& args)
{
    const size_t SIZE = 256;
    char buffer[SIZE];
    String8 result;
    result.append("AudioStreamInMSM72xx::dump\n");
    snprintf(buffer, SIZE, "\tsample rate: %d\n", sampleRate());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tbuffer size: %d\n", bufferSize());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tchannel count: %d\n", channelCount());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tformat: %d\n", format());
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmHardware: %p\n", mHardware);
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmFd count: %d\n", mFd);
    result.append(buffer);
    snprintf(buffer, SIZE, "\tmRetryCount: %d\n", mRetryCount);
    result.append(buffer);
    ::write(fd, result.string(), result.size());
    return NO_ERROR;
}

// ----------------------------------------------------------------------------

extern "C" AudioHardwareInterface* createAudioHardware(void) {
    return new AudioHardware();
}

}; //namespace android
