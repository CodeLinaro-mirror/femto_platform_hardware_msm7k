/*
 * Copyright (c) 2011, Code Aurora Forum. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *   * Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 *   * Redistributions in binary form must reproduce the above
 *     copyright notice, this list of conditions and the following
 *     disclaimer in the documentation and/or other materials provided
 *     with the distribution.
 *   * Neither the name of Code Aurora Forum, Inc. nor the names of its
 *     contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
#ifndef _MSM8960_USE_CASES_H_
#define _MSM8960_USE_CASES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "alsa_ucm.h"
#include "alsa_audio.h"
#define SND_UCM_END_OF_LIST "end"

/* ACDB Device ID macros */
#define CAP_RX 0x1
#define CAP_TX 0x2
#define CAP_VOICE 0x4
#define DEVICE_HANDSET_RX_ACDB_ID                       7 // HANDSET_SPKR
#define DEVICE_HANDSET_TX_ACDB_ID                       4 // HANDSET_MIC
#define DEVICE_SPEAKER_RX_ACDB_ID                       15// SPKR_PHONE_SPKR_STEREO
#define DEVICE_SPEAKER_TX_ACDB_ID                       11// SPKR_PHONE_MIC
#define DEVICE_HEADSET_RX_ACDB_ID                       10// HEADSET_SPKR_STEREO
#define DEVICE_HEADSET_TX_ACDB_ID                       8 // HEADSET_MIC
#define DEVICE_DUALMIC_HANDSET_TX_BROADSIDE_ACDB_ID     5 // HANDSET_MIC_BROADSIDE
#define DEVICE_DUALMIC_HANDSET_TX_ENDFIRE_ACDB_ID       6 // HANDSET_MIC_ENDFIRE
#define DEVICE_DUALMIC_SPEAKER_TX_BROADSIDE_ACDB_ID     12// SPKR_PHONE_MIC_BROADSIDE
#define DEVICE_DUALMIC_SPEAKER_TX_ENDFIRE_ACDB_ID       13// SPKR_PHONE_MIC_ENDFIRE
#define DEVICE_TTY_HEADSET_MONO_RX_ACDB_ID              17// TTY_HEADSET_SPKR
#define DEVICE_TTY_HEADSET_MONO_TX_ACDB_ID              16// TTY_HEADSET_MIC
#define DEVICE_BT_SCO_RX_ACDB_ID                        22// BT_SCO_SPKR
#define DEVICE_BT_SCO_TX_ACDB_ID                        21// BT_SCO_SPKR
#define DEVICE_BT_SCO_RX_WB_ACDB_ID                     39// BT_SCO_WB_SPKR
#define DEVICE_BT_SCO_TX_WB_ACDB_ID                     38// BT_SCO_WB_MIC
#define DEVICE_SPEAKER_HEADSET_RX_ACDB_ID               DEVICE_HEADSET_RX_ACDB_ID // Use headset calibration
#define DEVICE_HDMI_STEREO_RX_ACDB_ID                   18// HDMI_SPKR
#define DEVICE_ANC_HEADSET_STEREO_RX_ACDB_ID            26//ANC RX, same as regular headset

/* mixer control type */
#define TYPE_INT            0
#define TYPE_STR            1

/* Get mixer control count */
#define NO_OF_CONTROLS(name) (sizeof(name)/sizeof(mixer_control_t))

/* mixer control structure */
typedef struct mixer_control {
    const char *control_name;
    unsigned type;
    unsigned value;
    const char *string;
}mixer_control_t;

/* Use case mixer controls structure */
typedef struct card_mctrl {
    const char *case_name;
    int ena_mixer_count;
    mixer_control_t *ena_mixer_list;
    int dis_mixer_count;
    mixer_control_t *dis_mixer_list;
    const char *dev_name;
    int acdb_id;
    int capability;
}card_mctrl_t;

/* identifier node structure for identifier list*/
struct snd_ucm_ident_node {
    int active;
    char *ident;
    struct snd_ucm_ident_node *next;
};

/* SND card context structure */
typedef struct card_ctxt {
    const char *card_name;
    int card_number;
    const char *control_device;
    struct mixer *mixer_handle;
    char *current_verb;
    struct snd_ucm_ident_node *dev_list_head;
    struct snd_ucm_ident_node *mod_list_head;
    pthread_mutex_t card_lock;
    pthread_mutexattr_t card_lock_attr;
    card_mctrl_t *card_ctrl;
}card_ctxt_t;

/** use case manager structure */
struct snd_use_case_mgr {
    int snd_card_index;
    int device_list_count;
    int modifier_list_count;
    char **current_device_list;
    char **current_modifier_list;
    int current_tx_device;
    int current_rx_device;
    card_ctxt_t *card_ctxt_ptr;
};

/* Mixer controls lists per use case/device */
static mixer_control_t HiFi_enable[] = {
    {"SLIMBUS_0_RX Audio Mixer MultiMedia1", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFi_disable[] = {
    {"SLIMBUS_0_RX Audio Mixer MultiMedia1", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiRec_enable[] = {
    {"MultiMedia1 Mixer SLIM_0_TX", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiRec_disable[] = {
    {"MultiMedia1 Mixer SLIM_0_TX", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiLP_enable[] = {
    {"SLIMBUS_0_RX Audio Mixer MultiMedia3", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiLP_disable[] = {
    {"SLIMBUS_0_RX Audio Mixer MultiMedia3", TYPE_INT, 0, NULL},
};

static mixer_control_t VoiceCall_enable[] = {
    {"SLIM_0_RX_Voice Mixer CSVoice", TYPE_INT, 1, NULL},
    {"Voice_Tx Mixer SLIM_0_TX_Voice", TYPE_INT, 1, NULL},
};

static mixer_control_t VoiceCall_disable[] = {
    {"SLIM_0_RX_Voice Mixer CSVoice", TYPE_INT, 0, NULL},
    {"Voice_Tx Mixer SLIM_0_TX_Voice", TYPE_INT, 0, NULL},
};

static mixer_control_t VoiceCallTx_enable[] = {
    {"SLIM_0_RX_Voice Mixer CSVoice", TYPE_INT, 1, NULL},
    {"Voice_Tx Mixer SLIM_0_TX_Voice", TYPE_INT, 1, NULL},
};

static mixer_control_t VoiceCallTx_disable[] = {
    {"SLIM_0_RX_Voice Mixer CSVoice", TYPE_INT, 0, NULL},
    {"Voice_Tx Mixer SLIM_0_TX_Voice", TYPE_INT, 0, NULL},
};

static mixer_control_t FMDigitalRadio_enable[] = {
    {"Internal FM RX Volume", TYPE_INT, 0, NULL},
    {"SLIMBUS_0_RX Port Mixer INTERNAL_FM_TX", TYPE_INT, 1, NULL},
    {"SLIMBUS_0_RX Switch", TYPE_INT, 1, NULL},
};

static mixer_control_t FMDigitalRadio_disable[] = {
    {"SLIMBUS_0_RX Port Mixer INTERNAL_FM_TX", TYPE_INT, 0, NULL},
    {"SLIMBUS_0_RX Switch", TYPE_INT, 0, NULL},
};

static mixer_control_t FMREC_enable[] = {
    {"MultiMedia1 Mixer INTERNAL_FM_TX", TYPE_INT, 1, NULL},
};

static mixer_control_t FMREC_disable[] = {
    {"MultiMedia1 Mixer INTERNAL_FM_TX", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiFMTx_enable[] = {
    {"INTERNAL_FM_RX Audio Mixer MultiMedia1", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiFMTx_disable[] = {
    {"INTERNAL_FM_RX Audio Mixer MultiMedia1", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiSpeakerFMTx_enable[] = {
    {"INTERNAL_FM_RX Audio Mixer MultiMedia1", TYPE_INT, 1, NULL},
    {"SLIMBUS_0_RX Audio Mixer MultiMedia1", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiSpeakerFMTx_disable[] = {
    {"SLIMBUS_0_RX Audio Mixer MultiMedia1", TYPE_INT, 0, NULL},
    {"INTERNAL_FM_RX Audio Mixer MultiMedia1", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiBTSCORx_enable[] = {
    {"INTERNAL_BT_SCO_RX Audio Mixer MultiMedia1", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiBTSCORx_disable[] = {
    {"INTERNAL_BT_SCO_RX Audio Mixer MultiMedia1", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiBTSCOTx_enable[] = {
    {"MultiMedia1 Mixer INTERNAL_BT_SCO_TX", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiBTSCOTx_disable[] = {
    {"MultiMedia1 Mixer INTERNAL_BT_SCO_TX", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiLPBTSCORx_enable[] = {
    {"INTERNAL_BT_SCO_RX Audio Mixer MultiMedia3", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiLPBTSCORx_disable[] = {
    {"INTERNAL_BT_SCO_RX Audio Mixer MultiMedia3", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiLPBTSCOTx_enable[] = {
    {"INTERNAL_BT_SCO_RX Audio Mixer MultiMedia3", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiLPBTSCOTx_disable[] = {
    {"INTERNAL_BT_SCO_RX Audio Mixer MultiMedia3", TYPE_INT, 0, NULL},
};

static mixer_control_t VoiceCallBTSCOTx_enable[] = {
    {"Internal BTSCO SampleRate", TYPE_STR, 0, "8000"},
    {"INTERNAL_BT_SCO_RX_Voice Mixer CSVoice", TYPE_INT, 1, NULL},
    {"Voice_Tx Mixer INTERNAL_BT_SCO_TX_Voice", TYPE_INT, 1, NULL},
};

static mixer_control_t VoiceCallBTSCOTx_disable[] = {
    {"Internal BTSCO SampleRate", TYPE_STR, 0, "8000"},
    {"INTERNAL_BT_SCO_RX_Voice Mixer CSVoice", TYPE_INT, 0, NULL},
    {"Voice_Tx Mixer INTERNAL_BT_SCO_TX_Voice", TYPE_INT, 0, NULL},
};

static mixer_control_t VoiceCallBTSCOWBTx_enable[] = {
    {"Internal BTSCO SampleRate", TYPE_STR, 0, "16000"},
    {"INTERNAL_BT_SCO_RX_Voice Mixer CSVoice", TYPE_INT, 1, NULL},
    {"Voice_Tx Mixer INTERNAL_BT_SCO_TX_Voice", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiHDMI_enable[] = {
    {"HDMI Mixer MultiMedia1", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiHDMI_disable[] = {
    {"HDMI Mixer MultiMedia1", TYPE_INT, 0, NULL},
};

static mixer_control_t HiFiLPHDMI_enable[] = {
    {"HDMI Mixer MultiMedia3", TYPE_INT, 1, NULL},
};

static mixer_control_t HiFiLPHDMI_disable[] = {
    {"HDMI Mixer MultiMedia3", TYPE_INT, 0, NULL},
};

static mixer_control_t VoipCall_enable[] = {
    {"SLIM_0_RX_Voice Mixer Voip", TYPE_INT, 1, NULL},
};

static mixer_control_t VoipCall_disable[] = {
    {"SLIM_0_RX_Voice Mixer Voip", TYPE_INT, 0, NULL},
};

static mixer_control_t Speaker_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX3 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT2 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT4 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 100, NULL},
    {"LINEOUT2 Volume", TYPE_INT, 100, NULL},
};

static mixer_control_t Speaker_disable[] = {
    {"RX3 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT2 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT4 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 0, NULL},
    {"LINEOUT2 Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t Headset_enable[] = {
    {"SLIM_0_TX Channels", TYPE_STR, 0, "One"},
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC5"},
    {"DEC5 MUX", TYPE_STR, 0, "ADC2"},
    {"DEC5 Volume", TYPE_INT, 0, NULL},
    {"ADC2 Volume", TYPE_INT, 100, NULL},
};

static mixer_control_t Headset_disable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC5 MUX", TYPE_STR, 0, "ZERO"},
    {"ADC2 Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t Handset_enable[] = {
    {"SLIM_0_TX Channels", TYPE_STR, 0, "One"},
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC6"},
    {"DEC6 Volume", TYPE_INT, 0, NULL},
    {"DEC6 MUX", TYPE_STR, 0, "ADC1"},
    {"ADC1 Volume", TYPE_INT, 100, NULL},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 1, NULL},
};

static mixer_control_t Handset_disable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC6 MUX", TYPE_STR, 0, "ZERO"},
    {"ADC1 Volume", TYPE_INT, 0, NULL},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 0, NULL},
};

static mixer_control_t Line_enable[] = {
    {"SLIM_0_TX Channels", TYPE_STR, 0, "One"},
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC1"},
    {"DEC1 MUX", TYPE_STR, 0, "DMIC1"},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 1, NULL},
};

static mixer_control_t Line_disable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC1 MUX", TYPE_STR, 0, "ZERO"},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 0, NULL},
};

static mixer_control_t Headphones_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"HPHL DAC Switch", TYPE_INT, 1, NULL},
    {"HPHR DAC Switch", TYPE_INT, 1, NULL},
    {"HPHL Volume", TYPE_INT, 90, NULL},
    {"HPHR Volume", TYPE_INT, 90, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
    {"RX2 Digital Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t Headphones_disable[] = {
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"HPHL DAC Switch", TYPE_INT, 0, NULL},
    {"HPHR DAC Switch", TYPE_INT, 0, NULL},
    {"HPHL Volume", TYPE_INT, 0, NULL},
    {"HPHR Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t ANCHeadphones_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"HPHL DAC Switch", TYPE_INT, 1, NULL},
    {"HPHR DAC Switch", TYPE_INT, 1, NULL},
    {"HPHL Volume", TYPE_INT, 90, NULL},
    {"HPHR Volume", TYPE_INT, 90, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
    {"RX2 Digital Volume", TYPE_INT, 0, NULL},
    {"ANC1 MUX", TYPE_STR, 0, "ADC4"},
    {"ANC2 MUX", TYPE_STR, 0, "ADC4"},
    {"ANC2 MUX", TYPE_STR, 0, "ADC3"},
    {"ADC3 Volume", TYPE_INT, 100, NULL},
    {"ADC4 Volume", TYPE_INT, 100, NULL},
    {"MICBIAS3 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"MICBIAS4 CAPLESS Switch", TYPE_INT, 1, NULL},
};

static mixer_control_t ANCHeadphones_disable[] = {
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"HPHL DAC Switch", TYPE_INT, 0, NULL},
    {"HPHR DAC Switch", TYPE_INT, 0, NULL},
    {"HPHL Volume", TYPE_INT, 0, NULL},
    {"HPHR Volume", TYPE_INT, 0, NULL},
    {"ANC1 MUX", TYPE_STR, 0, "ZERO"},
    {"ANC2 MUX", TYPE_STR, 0, "ZERO"},
    {"ANC2 MUX", TYPE_STR, 0, "XERO"},
    {"ADC3 Volume", TYPE_INT, 0, NULL},
    {"ADC4 Volume", TYPE_INT, 0, NULL},
    {"MICBIAS3 CAPLESS Switch", TYPE_INT, 0, NULL},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 0, NULL},
    {"MICBIAS4 CAPLESS Switch", TYPE_INT, 0, NULL},
};

static mixer_control_t Speaker_Headset_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "One"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"HPHL DAC Switch", TYPE_INT, 1, NULL},
    {"HPHR DAC Switch", TYPE_INT, 1, NULL},
    {"HPHL Volume", TYPE_INT, 90, NULL},
    {"HPHR Volume", TYPE_INT, 90, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
    {"RX2 Digital Volume", TYPE_INT, 0, NULL},
    {"RX3 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 100, NULL},
    {"LINEOUT3 Volume", TYPE_INT, 100, NULL},
};

static mixer_control_t Speaker_Headset_disable[] = {
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"HPHL DAC Switch", TYPE_INT, 0, NULL},
    {"HPHR DAC Switch", TYPE_INT, 0, NULL},
    {"HPHL Volume", TYPE_INT, 0, NULL},
    {"HPHR Volume", TYPE_INT, 0, NULL},
    {"RX3 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 0, NULL},
    {"LINEOUT3 Volume",TYPE_INT, 0, NULL},
};

static mixer_control_t Speaker_ANC_Headset_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"HPHL DAC Switch", TYPE_INT, 1, NULL},
    {"HPHR DAC Switch", TYPE_INT, 1, NULL},
    {"HPHL Volume", TYPE_INT, 90, NULL},
    {"HPHR Volume", TYPE_INT, 90, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
    {"RX2 Digital Volume", TYPE_INT, 0, NULL},
    {"ANC1 MUX", TYPE_STR, 0, "ADC4"},
    {"ANC2 MUX", TYPE_STR, 0, "ADC4"},
    {"ANC2 MUX", TYPE_STR, 0, "ADC3"},
    {"ADC3 Volume", TYPE_INT, 100, NULL},
    {"ADC4 Volume", TYPE_INT, 100, NULL},
    {"MICBIAS3 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"MICBIAS4 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"RX3 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 1, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 100, NULL},
    {"LINEOUT3 Volume", TYPE_INT, 100, NULL},
};

static mixer_control_t Speaker_ANC_Headset_disable[] = {
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"HPHL DAC Switch", TYPE_INT, 0, NULL},
    {"HPHR DAC Switch", TYPE_INT, 0, NULL},
    {"HPHL Volume", TYPE_INT, 0, NULL},
    {"HPHR Volume", TYPE_INT, 0, NULL},
    {"ANC1 MUX", TYPE_STR, 0, "ZERO"},
    {"ANC2 MUX", TYPE_STR, 0, "ZERO"},
    {"ANC2 MUX", TYPE_STR, 0, "XERO"},
    {"ADC3 Volume", TYPE_INT, 0, NULL},
    {"ADC4 Volume", TYPE_INT, 0, NULL},
    {"MICBIAS3 CAPLESS Switch", TYPE_INT, 0, NULL},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 0, NULL},
    {"MICBIAS4 CAPLESS Switch", TYPE_INT, 0, NULL},
    {"RX3 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 0, NULL},
    {"LINEOUT3 Volume",TYPE_INT, 0, NULL},
};

static mixer_control_t Speaker_FM_Tx_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX3 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 0, NULL},
    {"LINEOUT3 Volume",TYPE_INT, 0, NULL},
};

static mixer_control_t Speaker_FM_Tx_disable[] = {
    {"RX3 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX4 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"LINEOUT1 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT3 DAC Switch", TYPE_INT, 0, NULL},
    {"LINEOUT1 Volume", TYPE_INT, 0, NULL},
    {"LINEOUT3 Volume",TYPE_INT, 0, NULL},
};

static mixer_control_t Earpiece_enable[] = {
    {"SLIM_0_RX Channels", TYPE_STR, 0, "One"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"DAC1 Switch", TYPE_INT, 1, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t Earpiece_disable[] = {
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"DAC1 Switch", TYPE_INT, 0, NULL},
};

static mixer_control_t CaptureVoice_enable[] = {
    {"Voice_Tx Mixer SLIM_0_TX_Voice", TYPE_INT, 1, NULL},
};

static mixer_control_t CaptureVoice_disable[] = {
    {"Voice_Tx Mixer SLIM_0_TX_Voice", TYPE_INT, 0, NULL},
};

static mixer_control_t TTY_Headset_Rx_enable[] = {
    {"TTY Mode", TYPE_STR, 0, "VCO"},
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"HPHL DAC Switch", TYPE_INT, 1, NULL},
    {"HPHR DAC Switch", TYPE_INT, 1, NULL},
    {"HPHL Volume", TYPE_INT, 90, NULL},
    {"HPHR Volume", TYPE_INT, 90, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
    {"RX2 Digital Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t TTY_Headset_Rx_disable[] = {
    {"TTY Mode", TYPE_STR, 0, "ZERO"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"HPHL DAC Switch", TYPE_INT, 0, NULL},
    {"HPHR DAC Switch", TYPE_INT, 0, NULL},
    {"HPHL Volume", TYPE_INT, 0, NULL},
    {"HPHR Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t TTY_Headset_Tx_enable[] = {
    {"TTY Mode", TYPE_STR, 0, "HCO"},
    {"SLIM_0_TX Channels", TYPE_STR, 0, "One"},
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC5"},
    {"DEC5 MUX", TYPE_STR, 0, "ADC2"},
    {"DEC5 Volume", TYPE_INT, 0, NULL},
    {"ADC2 Volume", TYPE_INT, 100, NULL},
};

static mixer_control_t TTY_Headset_Tx_disable[] = {
    {"TTY Mode", TYPE_STR, 0, "ZERO"},
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC5 MUX", TYPE_STR, 0, "ZERO"},
    {"ADC2 Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t TTY_Full_Rx_enable[] = {
    {"TTY Mode", TYPE_STR, 0, "FULL"},
    {"SLIM_0_RX Channels", TYPE_STR, 0, "Two"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "RX1"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "RX2"},
    {"HPHL DAC Switch", TYPE_INT, 1, NULL},
    {"HPHR DAC Switch", TYPE_INT, 1, NULL},
    {"HPHL Volume", TYPE_INT, 90, NULL},
    {"HPHR Volume", TYPE_INT, 90, NULL},
    {"RX1 Digital Volume", TYPE_INT, 0, NULL},
    {"RX2 Digital Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t TTY_Full_Rx_disable[] = {
    {"TTY Mode", TYPE_STR, 0, "ZERO"},
    {"RX1 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"RX2 MIX1 INP1", TYPE_STR, 0, "ZERO"},
    {"HPHL DAC Switch", TYPE_INT, 0, NULL},
    {"HPHR DAC Switch", TYPE_INT, 0, NULL},
    {"HPHL Volume", TYPE_INT, 0, NULL},
    {"HPHR Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t TTY_Full_Tx_enable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC5"},
    {"DEC5 MUX", TYPE_STR, 0, "ADC2"},
    {"DEC5 Volume", TYPE_INT, 0, NULL},
    {"ADC2 Volume", TYPE_INT, 100, NULL},
};

static mixer_control_t TTY_Full_Tx_disable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC5 MUX", TYPE_STR, 0, "ZERO"},
    {"ADC2 Volume", TYPE_INT, 0, NULL},
};

static mixer_control_t DMIC_Broadside_enable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC1"},
    {"DEC1 MUX", TYPE_STR, 0, "DMIC1"},
    {"SLIM TX8 MUX", TYPE_STR, 0, "DEC2"},
    {"DEC2 MUX", TYPE_STR, 0, "DMIC2"},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"SLIM_0_TX Channels", TYPE_STR, 0, "Two"},
};

static mixer_control_t DMIC_Broadside_disable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC1 MUX", TYPE_STR, 0, "ZERO"},
    {"SLIM TX8 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC2 MUX", TYPE_STR, 0, "ZERO"},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 0, NULL},
};

static mixer_control_t DMIC_Endfire_enable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "DEC1"},
    {"DEC1 MUX", TYPE_STR, 0, "DMIC1"},
    {"SLIM TX8 MUX", TYPE_STR, 0, "DEC3"},
    {"DEC3 MUX", TYPE_STR, 0, "DMIC3"},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"MICBIAS3 CAPLESS Switch", TYPE_INT, 1, NULL},
    {"SLIM_0_TX Channels", TYPE_STR, 0, "Two"},
};

static mixer_control_t DMIC_Endfire_disable[] = {
    {"SLIM TX7 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC1 MUX", TYPE_STR, 0, "ZERO"},
    {"SLIM TX8 MUX", TYPE_STR, 0, "ZERO"},
    {"DEC3 MUX", TYPE_STR, 0, "ZERO"},
    {"MICBIAS1 CAPLESS Switch", TYPE_INT, 0, NULL},
    {"MICBIAS3 CAPLESS Switch", TYPE_INT, 0, NULL},
};

/* Mixer controls mapping per use case/device */
static card_mctrl_t snd_soc_msm_ctrl[] = {
    { "HiFi",  NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi Rec", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiSpeaker", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecLine", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecDMIC Broadside", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecDMIC Endfire", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecSpeaker DMIC Broadside", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecSpeaker DMIC Endfire", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiHeadphones", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecHeadset", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecHandset", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiEarpiece", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiANC Headset", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiSpeaker Headset", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiSpeaker ANC Headset", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiFM Tx", NO_OF_CONTROLS(HiFiFMTx_enable), HiFiFMTx_enable, NO_OF_CONTROLS(HiFiFMTx_disable), HiFiFMTx_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiSpeaker FM Tx", NO_OF_CONTROLS(HiFiSpeakerFMTx_enable), HiFiSpeakerFMTx_enable, NO_OF_CONTROLS(HiFiSpeakerFMTx_disable),
      HiFiSpeakerFMTx_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiHDMI", NO_OF_CONTROLS(HiFiHDMI_enable), HiFiHDMI_enable, NO_OF_CONTROLS(HiFiHDMI_disable), HiFiHDMI_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiBT SCO Rx", NO_OF_CONTROLS(HiFiBTSCORx_enable), HiFiBTSCORx_enable, NO_OF_CONTROLS(HiFiBTSCORx_disable), HiFiBTSCORx_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecBT SCO Tx", NO_OF_CONTROLS(HiFiBTSCOTx_enable), HiFiBTSCOTx_enable, NO_OF_CONTROLS(HiFiBTSCOTx_disable), HiFiBTSCOTx_disable, "hw:0,0",
      0, 0,
    },
    { "HiFiBT SCO WB Rx", NO_OF_CONTROLS(HiFiBTSCORx_enable), HiFiBTSCORx_enable, NO_OF_CONTROLS(HiFiBTSCORx_disable), HiFiBTSCORx_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi RecBT SCO WB Tx", NO_OF_CONTROLS(HiFiBTSCOTx_enable), HiFiBTSCOTx_enable, NO_OF_CONTROLS(HiFiBTSCOTx_disable), HiFiBTSCOTx_disable, "hw:0,0",
      0, 0,
    },
    { "HiFi Low Power", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerSpeaker", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerHeadphones", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerEarpiece", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerANC Headset", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerSpeaker Headset", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerSpeaker ANC Headset", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerSpeaker FM Tx", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerFM Tx", 0, NULL, 0, NULL, "hw:0,4", 
      0, 0,
    },
    { "HiFi Low PowerHDMI", NO_OF_CONTROLS(HiFiLPHDMI_enable), HiFiLPHDMI_enable, NO_OF_CONTROLS(HiFiLPHDMI_disable), HiFiLPHDMI_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerBT SCO Rx", NO_OF_CONTROLS(HiFiLPBTSCORx_enable), HiFiLPBTSCORx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCORx_disable), HiFiLPBTSCORx_disable, "hw:0,4", 
      0, 0,
    },
    { "HiFi Low PowerBT SCO Tx", NO_OF_CONTROLS(HiFiLPBTSCOTx_enable), HiFiLPBTSCOTx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCOTx_disable), HiFiLPBTSCOTx_disable, "hw:0,4", 
      0, 0,
    },
    { "HiFi Low PowerBT SCO WB Rx", NO_OF_CONTROLS(HiFiLPBTSCORx_enable), HiFiLPBTSCORx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCORx_disable), HiFiLPBTSCORx_disable, "hw:0,4",
      0, 0,
    },
    { "HiFi Low PowerBT SCO WB Tx", NO_OF_CONTROLS(HiFiLPBTSCOTx_enable), HiFiLPBTSCOTx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCOTx_disable), HiFiLPBTSCOTx_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPA", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPASpeaker", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPAHeadphones", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPAEarpiece", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPAANC Headset", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPASpeaker Headset", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPASpeaker ANC Headset", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPASpeaker FM Tx", NO_OF_CONTROLS(HiFiLP_enable), HiFiLP_enable, NO_OF_CONTROLS(HiFiLP_disable), HiFiLP_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPAFM Tx", 0, NULL, 0, NULL, "hw:0,4",
      0, 0,
    },
    { "Play LPAHDMI", NO_OF_CONTROLS(HiFiLPHDMI_enable), HiFiLPHDMI_enable, NO_OF_CONTROLS(HiFiLPHDMI_disable), HiFiLPHDMI_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPABT SCO Rx", NO_OF_CONTROLS(HiFiLPBTSCORx_enable), HiFiLPBTSCORx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCORx_disable), HiFiLPBTSCORx_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPABT SCO Tx", NO_OF_CONTROLS(HiFiLPBTSCOTx_enable), HiFiLPBTSCOTx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCOTx_disable), HiFiLPBTSCOTx_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPABT SCO WB Rx", NO_OF_CONTROLS(HiFiLPBTSCORx_enable), HiFiLPBTSCORx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCORx_disable), HiFiLPBTSCORx_disable, "hw:0,4",
      0, 0,
    },
    { "Play LPABT SCO WB Tx", NO_OF_CONTROLS(HiFiLPBTSCOTx_enable), HiFiLPBTSCOTx_enable,
      NO_OF_CONTROLS(HiFiLPBTSCOTx_disable), HiFiLPBTSCOTx_disable, "hw:0,4",
      0, 0,
    },
    { "Voice Call", NO_OF_CONTROLS(VoiceCall_enable), VoiceCall_enable, NO_OF_CONTROLS(VoiceCall_disable), VoiceCall_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallSpeaker", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallLine", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallDMIC Broadside", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallDMIC Endfire", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallSpeaker DMIC Broadside", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable,
      NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallSpeaker DMIC Endfire", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable,
      NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallHeadphones", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallHeadset", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallANC Headset", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallHandset", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallEarpiece", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallSpeaker Headset", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallSpeaker ANC Headset", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallSpeaker FM Tx", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallFM Tx", 0, NULL, 0, NULL, "hw:0,2", /* Valid case?? */
      0, 0,
    },
    { "Voice CallBT SCO Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallBTSCOTx_disable), VoiceCallBTSCOTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallBT SCO Tx", NO_OF_CONTROLS(VoiceCallBTSCOTx_enable), VoiceCallBTSCOTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallBT SCO WB Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallBTSCOTx_disable), VoiceCallBTSCOTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallBT SCO WB Tx", NO_OF_CONTROLS(VoiceCallBTSCOWBTx_enable), VoiceCallBTSCOWBTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallHDMI", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2", /* Valid case?? */
      0, 0,
    },
    { "Voice CallTTY Headset Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallTTY Headset Tx", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice CallTTY Full Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Voice CallTTY Full Tx", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Voice Call IP", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPSpeaker", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPLine", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPHeadphones", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPHeadset", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPHandset", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPANC Headset", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPSpeaker Headset", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPSpeaker FM Tx", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPBluetooth", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPEarpiece", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPFM Tx", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPBT SCO Rx", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPBT SCO Tx", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "Voice Call IPHDMI", NO_OF_CONTROLS(VoipCall_enable), VoipCall_enable, NO_OF_CONTROLS(VoipCall_disable), VoipCall_disable, "hw:0,3",
      0, 0,
    },
    { "FM Digital Radio", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable, NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioSpeaker", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioHeadphones", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioEarpiece", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioANC Headset", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioSpeaker Headset", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioSpeaker ANC Headset", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioSpeaker FM Tx", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "FM Digital RadioFM Tx", 0, NULL, 0, NULL, NULL,
      0, 0,
    },
    { "FM Digital RadioHDMI", 0, NULL, 0, NULL, NULL,
      0, 0,
    },
    { "Play FM", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable, NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMSpeaker", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable, NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMHeadphones", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMEarpiece", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMANC Headset", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMSpeaker Headset", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMSpeaker ANC Headset", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMSpeaker FM Tx", NO_OF_CONTROLS(FMDigitalRadio_enable), FMDigitalRadio_enable,
      NO_OF_CONTROLS(FMDigitalRadio_disable), FMDigitalRadio_disable, NULL,
      0, 0,
    },
    { "Play FMFM Tx", 0, NULL, 0, NULL, NULL,
      0, 0,
    },
    { "Play FMHDMI", 0, NULL, 0, NULL, NULL,
      0, 0,
    },
    { "FM RECSpeaker", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECHeadphones", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECEarpiece", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECANC Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECSpeaker Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECSpeaker ANC Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECLine", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECDMIC Broadside", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECDMIC Endfire", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECSpeaker DMIC Broadside", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECSpeaker DMIC Endfire", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECHeadset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECHandset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECBT SCO Rx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECBT SCO Tx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECBT SCO WB Rx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM RECBT SCO WB Tx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMHeadphones", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMEarpiece", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMANC Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker ANC Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMHeadphones", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMEarpiece", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMANC Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker ANC Headset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMLine", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMDMIC Broadside", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMDMIC Endfire", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker DMIC Broadside", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMSpeaker DMIC Endfire", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMHeadset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMHandset", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMBT SCO Rx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMBT SCO Tx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMBT SCO WB Rx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "Capture FMBT SCO WB Tx", NO_OF_CONTROLS(FMREC_enable), FMREC_enable, NO_OF_CONTROLS(FMREC_disable), FMREC_disable, "hw:0,0",
      0, 0,
    },
    { "FM Tx", 0, NULL, 0, NULL, "hw:0,0",
      0, 0,
    },
    { "Speaker", NO_OF_CONTROLS(Speaker_enable), Speaker_enable, NO_OF_CONTROLS(Speaker_disable), Speaker_disable, NULL,
      DEVICE_SPEAKER_RX_ACDB_ID, CAP_RX,
    },
    { "Headset", NO_OF_CONTROLS(Headset_enable), Headset_enable, NO_OF_CONTROLS(Headset_disable), Headset_disable, NULL,
      DEVICE_HEADSET_TX_ACDB_ID, CAP_TX,
    },
    { "ANC Headset", NO_OF_CONTROLS(ANCHeadphones_enable), ANCHeadphones_enable, NO_OF_CONTROLS(ANCHeadphones_disable), ANCHeadphones_disable, NULL,
      DEVICE_ANC_HEADSET_STEREO_RX_ACDB_ID, CAP_RX,
    },
    { "Handset", NO_OF_CONTROLS(Handset_enable), Handset_enable, NO_OF_CONTROLS(Handset_disable), Handset_disable, NULL,
      DEVICE_HANDSET_TX_ACDB_ID, CAP_TX,
    },
    { "Line", NO_OF_CONTROLS(Line_enable), Line_enable, NO_OF_CONTROLS(Line_disable), Line_disable, NULL,
      DEVICE_HANDSET_TX_ACDB_ID, CAP_TX,
    },
    { "Headphones", NO_OF_CONTROLS(Headphones_enable), Headphones_enable, NO_OF_CONTROLS(Headphones_disable), Headphones_disable, NULL,
      DEVICE_HEADSET_RX_ACDB_ID, CAP_RX,
    },
    { "Earpiece", NO_OF_CONTROLS(Earpiece_enable), Earpiece_enable, NO_OF_CONTROLS(Earpiece_disable), Earpiece_disable, NULL,
      DEVICE_HANDSET_RX_ACDB_ID, CAP_RX,
    },
    { "Bluetooth", 0, NULL, 0, NULL, NULL,
      0, 0,
    },
    { "BT SCO Rx", 0, NULL, 0, NULL, "hw:0,2",
      DEVICE_BT_SCO_RX_ACDB_ID, CAP_RX,
    },
    { "BT SCO Tx", 0, NULL, 0, NULL, "hw:0,2",
      DEVICE_BT_SCO_TX_ACDB_ID, CAP_TX,
    },
    { "BT SCO WB Rx", 0, NULL, 0, NULL, "hw:0,2",
      DEVICE_BT_SCO_RX_WB_ACDB_ID, CAP_RX,
    },
    { "BT SCO WB Tx", 0, NULL, 0, NULL, "hw:0,2",
      DEVICE_BT_SCO_TX_WB_ACDB_ID, CAP_TX,
    },
    { "Speaker Headset", NO_OF_CONTROLS(Speaker_Headset_enable), Speaker_Headset_enable,
      NO_OF_CONTROLS(Speaker_Headset_disable), Speaker_Headset_disable, NULL,
      DEVICE_SPEAKER_HEADSET_RX_ACDB_ID, CAP_RX,
    },
    { "Speaker ANC Headset", NO_OF_CONTROLS(Speaker_ANC_Headset_enable), Speaker_ANC_Headset_enable,
      NO_OF_CONTROLS(Speaker_ANC_Headset_disable), Speaker_ANC_Headset_disable, NULL,
      DEVICE_ANC_HEADSET_STEREO_RX_ACDB_ID, CAP_RX,
    },
    { "Speaker FM Tx", NO_OF_CONTROLS(Speaker_FM_Tx_enable), Speaker_FM_Tx_enable, NO_OF_CONTROLS(Speaker_FM_Tx_disable), Speaker_FM_Tx_disable, "hw:0,5",
      DEVICE_SPEAKER_RX_ACDB_ID, CAP_RX,
    },
    { "HDMI", 0, NULL, 0, NULL, "hw:0,6",
      DEVICE_HDMI_STEREO_RX_ACDB_ID, CAP_RX,
    },
    { "TTY Headset Rx", NO_OF_CONTROLS(TTY_Headset_Rx_enable), TTY_Headset_Rx_enable,
      NO_OF_CONTROLS(TTY_Headset_Rx_disable), TTY_Headset_Rx_disable, "hw:0,2",
      DEVICE_TTY_HEADSET_MONO_RX_ACDB_ID, CAP_RX,
    },
    { "TTY Headset Tx", NO_OF_CONTROLS(TTY_Headset_Tx_enable), TTY_Headset_Tx_enable,
      NO_OF_CONTROLS(TTY_Headset_Tx_disable), TTY_Headset_Tx_disable, "hw:0,2",
      DEVICE_TTY_HEADSET_MONO_TX_ACDB_ID, CAP_TX,
    },
    { "TTY Full Rx", NO_OF_CONTROLS(TTY_Full_Rx_enable), TTY_Full_Rx_enable, NO_OF_CONTROLS(TTY_Full_Rx_disable), TTY_Full_Rx_disable, "hw:0,2",
      DEVICE_TTY_HEADSET_MONO_RX_ACDB_ID, CAP_RX,
    },
    { "TTY Full Tx", NO_OF_CONTROLS(TTY_Full_Tx_enable), TTY_Full_Tx_enable, NO_OF_CONTROLS(TTY_Full_Tx_disable), TTY_Full_Tx_disable, "hw:0,2",
      DEVICE_TTY_HEADSET_MONO_TX_ACDB_ID, CAP_TX,
    },
    { "DMIC Broadside", NO_OF_CONTROLS(DMIC_Broadside_enable), DMIC_Broadside_enable, NO_OF_CONTROLS(DMIC_Broadside_disable), DMIC_Broadside_disable, NULL,
      DEVICE_DUALMIC_HANDSET_TX_BROADSIDE_ACDB_ID, CAP_TX,
    },
    { "DMIC Endfire", NO_OF_CONTROLS(DMIC_Endfire_enable), DMIC_Endfire_enable, NO_OF_CONTROLS(DMIC_Endfire_disable), DMIC_Endfire_disable, NULL,
      DEVICE_DUALMIC_HANDSET_TX_ENDFIRE_ACDB_ID, CAP_TX,
    },
    { "Speaker DMIC Broadside", NO_OF_CONTROLS(DMIC_Broadside_enable), DMIC_Broadside_enable,
      NO_OF_CONTROLS(DMIC_Broadside_disable), DMIC_Broadside_disable, NULL,
      DEVICE_DUALMIC_SPEAKER_TX_BROADSIDE_ACDB_ID, CAP_TX,
    },
    { "Speaker DMIC Endfire", NO_OF_CONTROLS(DMIC_Endfire_enable), DMIC_Endfire_enable, NO_OF_CONTROLS(DMIC_Endfire_disable), DMIC_Endfire_disable, NULL,
      DEVICE_DUALMIC_SPEAKER_TX_ENDFIRE_ACDB_ID, CAP_TX,
    },
    { "Capture Voice", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable, NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceLine", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable, NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceDMIC Broadside", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable,
      NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceDMIC Endfire", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable,
      NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceSpeaker DMIC Broadside", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable,
      NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceSpeaker DMIC Endfire", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable,
      NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceHeadset", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable, NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceHandset", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable, NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceBT SCO Rx", 0, NULL, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceBT SCO Tx", 0, NULL, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Capture VoiceBluetooth", NO_OF_CONTROLS(CaptureVoice_enable), CaptureVoice_enable,
      NO_OF_CONTROLS(CaptureVoice_disable), CaptureVoice_disable, "hw:0,2",
      0, 0,
    },
    { "Play Music", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicSpeaker", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicHeadphones", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicEarpiece", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicANC Headset", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicSpeaker Headset", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicSpeaker ANC Headset", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicSpeaker FM Tx", NO_OF_CONTROLS(HiFi_enable), HiFi_enable, NO_OF_CONTROLS(HiFi_disable), HiFi_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicSpeaker FM Tx", NO_OF_CONTROLS(HiFiSpeakerFMTx_enable), HiFiSpeakerFMTx_enable, NO_OF_CONTROLS(HiFiSpeakerFMTx_disable),
      HiFiSpeakerFMTx_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicFM Tx", NO_OF_CONTROLS(HiFiFMTx_enable), HiFiFMTx_enable, NO_OF_CONTROLS(HiFiFMTx_disable), HiFiFMTx_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicHDMI", NO_OF_CONTROLS(HiFiHDMI_enable), HiFiHDMI_enable, NO_OF_CONTROLS(HiFiHDMI_disable), HiFiHDMI_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicLine", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicDMIC Broadside", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicDMIC Endfire", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicSpeaker DMIC Broadside", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicSpeaker DMIC Endfire", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicHeadset", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicHandset", NO_OF_CONTROLS(HiFiRec_enable), HiFiRec_enable, NO_OF_CONTROLS(HiFiRec_disable), HiFiRec_disable, "hw:0,0",
      0, 0,
    },
    { "Play MusicBT SCO Rx", NO_OF_CONTROLS(HiFiBTSCORx_enable), HiFiBTSCORx_enable, NO_OF_CONTROLS(HiFiBTSCORx_disable), HiFiBTSCORx_disable, "hw:0,0",
      0, 0,
    },
    { "Capture MusicBT SCO Tx", NO_OF_CONTROLS(HiFiBTSCOTx_enable), HiFiBTSCOTx_enable, NO_OF_CONTROLS(HiFiBTSCOTx_disable), HiFiBTSCOTx_disable, "hw:0,0",
      0, 0,
    },
    { "Play Voice", NO_OF_CONTROLS(VoiceCall_enable), VoiceCall_enable, NO_OF_CONTROLS(VoiceCall_disable), VoiceCall_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceSpeaker", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceLine", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceDMIC Broadside", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceDMIC Endfire", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceSpeaker DMIC Broadside", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceSpeaker DMIC Endfire", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceHeadphones", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceHeadset", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceHandset", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceANC Headset", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceSpeaker Headset", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceSpeaker ANC Headset", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceSpeaker FM Tx", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceEarpiece", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceFM Tx", 0, NULL, 0, NULL, "hw:0,2", /* Valid case?? */
      0, 0,
    },
    { "Play VoiceBT SCO Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallBTSCOTx_disable), VoiceCallBTSCOTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceBT SCO Tx", NO_OF_CONTROLS(VoiceCallBTSCOTx_enable), VoiceCallBTSCOTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceBT SCO WB Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallBTSCOTx_disable), VoiceCallBTSCOTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceBT SCO WB Tx", NO_OF_CONTROLS(VoiceCallBTSCOWBTx_enable), VoiceCallBTSCOWBTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceHDMI", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2", /* Valid case?? */
      0, 0,
    },
    { "Play VoiceTTY Headset Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceTTY Headset Tx", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { "Play VoiceTTY Full Rx", 0, NULL, NO_OF_CONTROLS(VoiceCallTx_disable), VoiceCallTx_disable, "hw:0,2",
      0, 0,
    },
    { "Play VoiceTTY Full Tx", NO_OF_CONTROLS(VoiceCallTx_enable), VoiceCallTx_enable, 0, NULL, "hw:0,2",
      0, 0,
    },
    { SND_UCM_END_OF_LIST, 0, NULL, 0, NULL, NULL,
      0, 0,
    },
};

/* Context list per each sound card */
static card_ctxt_t card_ctxt_list[] = {
    { "snd_soc_msm", 0, "/dev/snd/controlC0", NULL, NULL, NULL, NULL, NULL, NULL, snd_soc_msm_ctrl,
    },
};

#define MAX_NUM_CARDS (sizeof(card_ctxt_list)/sizeof(struct card_ctxt))

/* Valid sound cards list */
static const char *card_list[] = {
    "snd_soc_msm",
};

/* New use cases, devices and modifiers added
 * which are not part of existing macros
 */
#define SND_USE_CASE_VERB_FM_REC         "FM REC"
#define SND_USE_CASE_VERB_HIFI_REC       "HiFi Rec"

#define SND_USE_CASE_DEV_FM_TX           "FM Tx"
#define SND_USE_CASE_DEV_ANC_HEADSET     "ANC Headset"
#define SND_USE_CASE_DEV_BTSCO_NB_RX        "BT SCO Rx"
#define SND_USE_CASE_DEV_BTSCO_NB_TX        "BT SCO Tx"
#define SND_USE_CASE_DEV_BTSCO_WB_RX        "BT SCO WB Rx"
#define SND_USE_CASE_DEV_BTSCO_WB_TX        "BT SCO WB Tx"
#define SND_USE_CASE_DEV_SPEAKER_HEADSET "Speaker Headset"
#define SND_USE_CASE_DEV_SPEAKER_ANC_HEADSET "Speaker ANC Headset"
#define SND_USE_CASE_DEV_SPEAKER_FM_TX   "Speaker FM Tx"
#define SND_USE_CASE_DEV_TTY_HEADSET_RX  "TTY Headset Rx"
#define SND_USE_CASE_DEV_TTY_HEADSET_TX  "TTY Headset Tx"
#define SND_USE_CASE_DEV_TTY_FULL_RX  "TTY Full Rx"
#define SND_USE_CASE_DEV_TTY_FULL_TX  "TTY Full Tx"
#define SND_USE_CASE_DEV_DUAL_MIC_BROADSIDE "DMIC Broadside"
#define SND_USE_CASE_DEV_DUAL_MIC_ENDFIRE "DMIC Endfire"
#define SND_USE_CASE_DEV_SPEAKER_DUAL_MIC_BROADSIDE "Speaker DMIC Broadside"
#define SND_USE_CASE_DEV_SPEAKER_DUAL_MIC_ENDFIRE "Speaker DMIC Endfire"
#define SND_USE_CASE_DEV_ALL             "all devices"

#define SND_USE_CASE_MOD_PLAY_FM         "Play FM"
#define SND_USE_CASE_MOD_CAPTURE_FM      "Capture FM"
#define SND_USE_CASE_MOD_PLAY_LPA        "Play LPA"
#define SND_USE_CASE_MOD_PLAY_VOIP       "Voice Call IP"
#define SND_USE_CASE_MOD_CAPTURE_VOIP    "Capture VOIP"

/* List of valid use cases */
static const char *verb_list[] = {
    SND_USE_CASE_VERB_INACTIVE,
    SND_USE_CASE_VERB_HIFI,
    SND_USE_CASE_VERB_HIFI_LOW_POWER,
    SND_USE_CASE_VERB_VOICECALL,
    SND_USE_CASE_VERB_IP_VOICECALL,
    SND_USE_CASE_VERB_DIGITAL_RADIO,
    SND_USE_CASE_VERB_FM_REC,
    SND_USE_CASE_VERB_HIFI_REC,
    SND_UCM_END_OF_LIST,
};

/* List of valid devices */
static const char *device_list[] = {
    SND_USE_CASE_DEV_NONE,
    SND_USE_CASE_DEV_SPEAKER,    /* SPEAKER RX */
    SND_USE_CASE_DEV_LINE,       /* BUILTIN-MIC TX */
    SND_USE_CASE_DEV_HEADPHONES, /* HEADSET RX */
    SND_USE_CASE_DEV_HEADSET,    /* HEADSET TX */
    SND_USE_CASE_DEV_HANDSET,    /* HANDSET TX */
    SND_USE_CASE_DEV_EARPIECE,   /* HANDSET RX */
    SND_USE_CASE_DEV_ANC_HEADSET, /* ANC HEADSET RX */
    SND_USE_CASE_DEV_SPEAKER_HEADSET, /* COMBO SPEAKER+HEADSET RX */
    SND_USE_CASE_DEV_SPEAKER_ANC_HEADSET, /* COMBO SPEAKER+ANC HEADSET RX */
    SND_USE_CASE_DEV_SPEAKER_FM_TX, /* COMBO SPEAKER+FM_TX RX */
    SND_USE_CASE_DEV_BTSCO_NB_RX,      /* BTSCO RX*/
    SND_USE_CASE_DEV_BTSCO_NB_TX,      /* BTSCO TX*/
    SND_USE_CASE_DEV_BTSCO_WB_RX,      /* BTSCO RX*/
    SND_USE_CASE_DEV_BTSCO_WB_TX,      /* BTSCO TX*/
    SND_USE_CASE_DEV_FM_TX,       /* FM RX */
    SND_USE_CASE_DEV_BLUETOOTH,  /* BLUETOOTH */
    SND_USE_CASE_DEV_HDMI,       /* HDMI RX */
    SND_USE_CASE_DEV_TTY_HEADSET_RX,    /*TTY HEADSET MONO RX */
    SND_USE_CASE_DEV_TTY_HEADSET_TX,    /*TTY HEADSET MONO TX */
    SND_USE_CASE_DEV_TTY_FULL_RX,    /*TTY FULL RX */
    SND_USE_CASE_DEV_TTY_FULL_TX,    /*TTY FULL TX */
    SND_USE_CASE_DEV_DUAL_MIC_BROADSIDE, /* DMIC Broadside */
    SND_USE_CASE_DEV_DUAL_MIC_ENDFIRE,    /* DMIC Endfire */
    SND_USE_CASE_DEV_SPEAKER_DUAL_MIC_BROADSIDE, /* DMIC Broadside */
    SND_USE_CASE_DEV_SPEAKER_DUAL_MIC_ENDFIRE,    /* DMIC Endfire */
    SND_UCM_END_OF_LIST,
};

/* List of valid modifiers */
static const char *mod_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_VOICE,
    SND_USE_CASE_MOD_PLAY_FM,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_USE_CASE_MOD_PLAY_LPA,
    SND_USE_CASE_MOD_PLAY_VOIP,
    SND_USE_CASE_MOD_CAPTURE_VOIP,
    SND_UCM_END_OF_LIST,
};

/* Structure to maintain the valid devices and
 * modifiers list per each use case */
struct use_case_verb {
    const char *use_case_name;
    const char **device_list;
    const char **modifier_list;
};

/* Valid device lists for specific use case */
static const char *HiFi_device_list[] = {
    SND_USE_CASE_DEV_SPEAKER,
    SND_USE_CASE_DEV_LINE,
    SND_USE_CASE_DEV_HEADPHONES,
    SND_USE_CASE_DEV_HEADSET,
    SND_USE_CASE_DEV_HANDSET,
    SND_USE_CASE_DEV_BLUETOOTH,
    SND_USE_CASE_DEV_EARPIECE,
    SND_USE_CASE_DEV_HDMI,
    SND_USE_CASE_DEV_BTSCO_NB_RX,
    SND_USE_CASE_DEV_BTSCO_NB_TX,
    SND_USE_CASE_DEV_BTSCO_WB_RX,
    SND_USE_CASE_DEV_BTSCO_WB_TX,
    SND_UCM_END_OF_LIST,
};

static const char *VoiceCall_device_list[] = {
    SND_USE_CASE_DEV_SPEAKER,
    SND_USE_CASE_DEV_LINE,
    SND_USE_CASE_DEV_HEADPHONES,
    SND_USE_CASE_DEV_HEADSET,
    SND_USE_CASE_DEV_HANDSET,
    SND_USE_CASE_DEV_BLUETOOTH,
    SND_USE_CASE_DEV_EARPIECE,
    SND_USE_CASE_DEV_HDMI,
    SND_USE_CASE_DEV_BTSCO_NB_RX,
    SND_USE_CASE_DEV_BTSCO_NB_TX,
    SND_USE_CASE_DEV_BTSCO_WB_RX,
    SND_USE_CASE_DEV_BTSCO_WB_TX,
    SND_UCM_END_OF_LIST,
};

static const char *FMREC_device_list[] = {
    SND_USE_CASE_DEV_NONE,
    SND_UCM_END_OF_LIST,
};

/* Valid modifiers lists for specific use case */
static const char *HiFi_modifier_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_VOICE,
    SND_USE_CASE_MOD_PLAY_FM,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_USE_CASE_MOD_PLAY_LPA,
    SND_UCM_END_OF_LIST,
};

static const char *HiFiLP_modifier_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_VOICE,
    SND_USE_CASE_MOD_PLAY_FM,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_UCM_END_OF_LIST,
};

static const char *VoiceCall_modifier_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_FM,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_USE_CASE_MOD_PLAY_LPA,
    SND_UCM_END_OF_LIST,
};

static const char *Radio_modifier_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_VOICE,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_USE_CASE_MOD_PLAY_LPA,
    SND_UCM_END_OF_LIST,
};

static const char *FMREC_modifier_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_VOICE,
    SND_USE_CASE_MOD_PLAY_FM,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_USE_CASE_MOD_PLAY_LPA,
    SND_UCM_END_OF_LIST,
};

static const char *FMTx_modifier_list[] = {
    SND_USE_CASE_MOD_CAPTURE_VOICE,
    SND_USE_CASE_MOD_CAPTURE_MUSIC,
    SND_USE_CASE_MOD_PLAY_MUSIC,
    SND_USE_CASE_MOD_PLAY_VOICE,
    SND_USE_CASE_MOD_PLAY_FM,
    SND_USE_CASE_MOD_CAPTURE_FM,
    SND_USE_CASE_MOD_PLAY_LPA,
    SND_UCM_END_OF_LIST,
};

/* Valid devices and modifiers list for each use case */
static struct use_case_verb use_case_verb_list[] = {
    { SND_USE_CASE_VERB_INACTIVE, NULL, NULL,
    },
    { SND_USE_CASE_VERB_HIFI, HiFi_device_list, HiFi_modifier_list,
    },
    { SND_USE_CASE_VERB_HIFI_LOW_POWER, HiFi_device_list, HiFiLP_modifier_list,
    },
    { SND_USE_CASE_VERB_VOICECALL, VoiceCall_device_list, VoiceCall_modifier_list,
    },
    { SND_USE_CASE_VERB_IP_VOICECALL, NULL, NULL,
    },
    { SND_USE_CASE_VERB_DIGITAL_RADIO, HiFi_device_list, Radio_modifier_list,
    },
    { SND_USE_CASE_VERB_FM_REC, FMREC_device_list, FMREC_modifier_list,
    },
    { SND_USE_CASE_VERB_HIFI_REC, HiFi_device_list, HiFi_modifier_list,
    },
};

/* List utility functions for maintaining enabled devices and modifiers */
static int snd_ucm_add_ident_to_list(struct snd_ucm_ident_node **head, const char *value);
static char *snd_ucm_get_value_at_index(struct snd_ucm_ident_node *head, int index);
static int snd_ucm_get_size_of_list(struct snd_ucm_ident_node *head);
static int snd_ucm_del_ident_from_list(struct snd_ucm_ident_node **head, const char *value);
static int snd_ucm_free_list(struct snd_ucm_ident_node **head);
static void snd_ucm_print_list(struct snd_ucm_ident_node *head);
static void snd_ucm_set_status_at_index(struct snd_ucm_ident_node *head, const char *ident, int status);
static int snd_ucm_get_status_at_index(struct snd_ucm_ident_node *head, const char *ident);

#ifdef __cplusplus
}
#endif

#endif
