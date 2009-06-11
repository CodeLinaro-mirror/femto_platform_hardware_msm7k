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

#ifndef ANDROID_AUDIO_HARDWARE_H
#define ANDROID_AUDIO_HARDWARE_H

#include <stdint.h>
#include <sys/types.h>

#include <utils/threads.h>

#include <hardware_legacy/AudioHardwareInterface.h>
#include <hardware_legacy/AudioHardwareBase.h>

extern "C" {
#include <linux/msm_audio.h>
#include <linux/msm_audio_voicememo.h>
}

namespace android {

// ----------------------------------------------------------------------------
// Kernel driver interface
//

#define AUDIO_IOCTL_MAGIC 'a'

#define AUDIO_START        _IOW(AUDIO_IOCTL_MAGIC, 0, unsigned)
#define AUDIO_STOP         _IOW(AUDIO_IOCTL_MAGIC, 1, unsigned)
#define AUDIO_FLUSH        _IOW(AUDIO_IOCTL_MAGIC, 2, unsigned)
#define AUDIO_GET_CONFIG   _IOR(AUDIO_IOCTL_MAGIC, 3, unsigned)
#define AUDIO_SET_CONFIG   _IOW(AUDIO_IOCTL_MAGIC, 4, unsigned)
#define AUDIO_GET_STATS    _IOR(AUDIO_IOCTL_MAGIC, 5, unsigned)
#define AUDIO_ENABLE_AUDPP _IOW(AUDIO_IOCTL_MAGIC, 6, unsigned)
#define AUDIO_SET_ADRC     _IOW(AUDIO_IOCTL_MAGIC, 7, unsigned)
#define AUDIO_SET_EQ       _IOW(AUDIO_IOCTL_MAGIC, 8, unsigned)
#define AUDIO_SET_RX_IIR   _IOW(AUDIO_IOCTL_MAGIC, 9, unsigned)

#define EQ_MAX_BAND_NUM	12

#define ADRC_ENABLE  0x0001
#define ADRC_DISABLE 0x0000
#define EQ_ENABLE    0x0002
#define EQ_DISABLE   0x0000
#define IIR_ENABLE   0x0004
#define IIR_DISABLE  0x0000

struct eq_filter_type {
    int16_t gain;
    uint16_t freq;
    uint16_t type;
    uint16_t qf;
};

struct eqalizer {
    uint16_t bands;
    uint16_t params[132];
};

struct rx_iir_filter {
    uint16_t num_bands;
    uint16_t iir_params[48];
};

struct msm_audio_config {
    uint32_t buffer_size;
    uint32_t buffer_count;
    uint32_t channel_count;
    uint32_t sample_rate;
    uint32_t codec_type;
    uint32_t unused[3];
};

struct msm_audio_stats {
    uint32_t out_bytes;
    uint32_t unused[3];
};

// PreProc
#define AUDPREPROC_IIR_FILTER_NUM 4
#define AUDPREPROC_IIR_FILTER_PAN_LEFT   0xFFFF
#define AUDPREPROC_IIR_FILTER_PAN_BOTH   0x0000
#define AUDPREPROC_IIR_FILTER_PAN_RIGHT  0x0001

#define AUDPP_CAL_AUDFMT_IIR_FILTER_PAN_LEFT   0xFFFF
#define AUDPP_CAL_AUDFMT_IIR_FILTER_PAN_BOTH   0x0000
#define AUDPP_CAL_AUDFMT_IIR_FILTER_PAN_RIGHT  0x0001

#define COEFF(msb,lsb) (lsb), (msb)

// AGC Config
struct tx_agc {
 unsigned short  cmd_id;
 unsigned short  tx_agc_param_mask;
 unsigned short  tx_agc_enable_flag;

 unsigned short  static_gain;
 signed short    adaptive_gain_flag;
 unsigned short  expander_th;
 unsigned short  expander_slope;
 unsigned short  compressor_th;
 unsigned short  compressor_slope;

 unsigned short  param_mask;
 unsigned short  aig_attackk;
 unsigned short  aig_leak_down;
 unsigned short  aig_leak_up;
 unsigned short  aig_max;
 unsigned short  aig_min;
 unsigned short  aig_releasek;
 unsigned short  aig_leakrate_fast;
 unsigned short  aig_leakrate_slow;
 unsigned short  attackk_msw;
 unsigned short  attackk_lsw;
 unsigned short  delay;
 unsigned short  releasek_msw;
 unsigned short  releasek_lsw;
 unsigned short  rms_tav;
};

// Default values for the AGG
struct tx_agc tx_agc_cfg[] = {
 {
  0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
 },

 /* for sampling rate 8 khz */
 {
  0,0,0,0x2000,0,0x0780,0xFF9A,0x1B0C,0xF333,
  0,0xffee,0x7f69,0x8097,0x7f65,0x200a,0xfff9,
  0x0020,0x0004,0x0000,0xc273,0x0018,0x0000,0xffee,0x01ec
 },

/* for sampling rate 11.025 khz */
 {
  0,0,0,0x2000,0,0x0780,0xFF9A,0x1B0C,0xF333,
  0,0xffee,0x7f69,0x8097,0x7f65,0x200a,0xfff9,
  0x0020,0x0004,0x0000,0xd1b1,0x0018,0x0000,0xfff3,0x01ec
 },

/* for sampling rate 12 khz */
 {
  0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
 },

/* for sampling rate 16 khz */
 {
  0,0,0,0x7F65,0,0x0780,0xFF9A,0x1B0C,0xF333,
  0,0xfff7,0x7f69,0x8097,0x7f65,0x200a,0xfffc,
  0x0020,0x0004,0xDF1C,0xE00B,0x0030,0xFFF6,0xFD4B,0x00F6
 },

/* for sampling rate 22.050 khz */
 {
  0,0,0,0x2000,0,0x0780,0xFF9A,0x1B0C,0xF333,
  0,0xffee,0x7f69,0x8097,0x7f65,0x200a,0xfff9,
  0x0020,0x0004,0xE7B0,0xDF86,0x0030,0xFFF9,0x762B,0x00F6
 },

/* for sampling rate 24 khz */
 {
  0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
 },

/* for sampling rate 32 khz */
 {
  0,0,0,0x2000,0,0x0780,0xFF9A,0x210C,0xF333,
  0,0xffee,0x7f69,0x8097,0x7f65,0x200a,0xfff9,
  0x0020,0x0004,0xEEFD,0xCA75,0x0030,0xFFFB,0x7E9B,0x00F6
 },
/* 44.1 MHz */
 {
  0,0,0,0x2000,0,0x0780,0xFF9A,0x210C,0xF333,
  0,0xffee,0x7f69,0x8097,0x7f65,0x200a,0xfff9,
  0x0020,0x0004,0xF38A,0xD708,0x0030,0xFFFC,0xBB10,0x00F6
 },

/* for sampling rate 48 khz */
 {
  0,0,0,0x2000,0,0x0780,0xFF9A,0x210C,0xF333,
  0,0xffee,0x7f69,0x8097,0x7f65,0x200a,0xfff9,
  0x0020,0x0004,0xF488,0x1001,0x0030,0xFFFC,0xFF10,0x00F6
 },
};

// Noise Suppressor
struct ns {
 unsigned short  cmd_id;
 unsigned short  ec_mode_new;
 unsigned short  dens_gamma_n;
 unsigned short  dens_nfe_block_size;
 unsigned short  dens_limit_ns;
 unsigned short  dens_limit_ns_d;
 unsigned short  wb_gamma_e;
 unsigned short  wb_gamma_n;
};

// Default values for the Noise Sippressor config.
struct ns ns_cfg[] = {
/* when Disabled the ns  */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 8 khz */
 {
  0,0,0x01E6,0x0190,0x287A,0x287A,0x0001,0x0008
 },

/* for sampling rate 11.025 khz */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 12 khz */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 16 khz */
 {
  0,0,0x01E6,0x0190,0x287A,0x287A,0x0001,0x0008
 },

/* for sampling rate 22.050 khz */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 24 khz */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 32 khz */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 44.1 khz */
 {
  0,0,0,0,0,0,0,0
 },

/* for sampling rate 48 khz */
 {
  0,0,0,0,0,0,0,0
 },
};

// IIR Config
struct tx_iir {
 unsigned short  cmd_id;
 unsigned short  active_flag;
 unsigned short  num_bands;
 unsigned short  numerator_coeff_b0_filter0_lsw;
 unsigned short  numerator_coeff_b0_filter0_msw;
 unsigned short  numerator_coeff_b1_filter0_lsw;
 unsigned short  numerator_coeff_b1_filter0_msw;
 unsigned short  numerator_coeff_b2_filter0_lsw;
 unsigned short  numerator_coeff_b2_filter0_msw;
 unsigned short  numerator_coeff_b0_filter1_lsw;
 unsigned short  numerator_coeff_b0_filter1_msw;
 unsigned short  numerator_coeff_b1_filter1_lsw;
 unsigned short  numerator_coeff_b1_filter1_msw;
 unsigned short  numerator_coeff_b2_filter1_lsw;
 unsigned short  numerator_coeff_b2_filter1_msw;
 unsigned short  numerator_coeff_b0_filter2_lsw;
 unsigned short  numerator_coeff_b0_filter2_msw;
 unsigned short  numerator_coeff_b1_filter2_lsw;
 unsigned short  numerator_coeff_b1_filter2_msw;
 unsigned short  numerator_coeff_b2_filter2_lsw;
 unsigned short  numerator_coeff_b2_filter2_msw;
 unsigned short  numerator_coeff_b0_filter3_lsw;
 unsigned short  numerator_coeff_b0_filter3_msw;
 unsigned short  numerator_coeff_b1_filter3_lsw;
 unsigned short  numerator_coeff_b1_filter3_msw;
 unsigned short  numerator_coeff_b2_filter3_lsw;
 unsigned short  numerator_coeff_b2_filter3_msw;
 unsigned short  denominator_coeff_a0_filter0_lsw;
 unsigned short  denominator_coeff_a0_filter0_msw;
 unsigned short  denominator_coeff_a1_filter0_lsw;
 unsigned short  denominator_coeff_a1_filter0_msw;
 unsigned short  denominator_coeff_a0_filter1_lsw;
 unsigned short  denominator_coeff_a0_filter1_msw;
 unsigned short  denominator_coeff_a1_filter1_lsw;
 unsigned short  denominator_coeff_a1_filter1_msw;
 unsigned short  denominator_coeff_a0_filter2_lsw;
 unsigned short  denominator_coeff_a0_filter2_msw;
 unsigned short  denominator_coeff_a1_filter2_lsw;
 unsigned short  denominator_coeff_a1_filter2_msw;
 unsigned short  denominator_coeff_a0_filter3_lsw;
 unsigned short  denominator_coeff_a0_filter3_msw;
 unsigned short  denominator_coeff_a1_filter3_lsw;
 unsigned short  denominator_coeff_a1_filter3_msw;

 unsigned short  shift_factor_filter0;
 unsigned short  shift_factor_filter1;
 unsigned short  shift_factor_filter2;
 unsigned short  shift_factor_filter3;

 unsigned short  channel_selected0;
 unsigned short  channel_selected1;
 unsigned short  channel_selected2;
 unsigned short  channel_selected3;

};

// Default Values for IIR
struct tx_iir iir_cfg[] = {
/* When disabling IIR */
 {
  0,0,
  0x0,
/* Band NCoeff  */
  0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
  0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
  0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
  0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
/* Band MCoeff  */
  0x0, 0x0, 0x0, 0x0,
  0x0, 0x0, 0x0, 0x0,
  0x0, 0x0, 0x0, 0x0,
  0x0, 0x0, 0x0, 0x0,
/* Shift factor */
  0x0,
  0x0,
  0x0,
  0x0,
/* channel selection */
  0x0,
  0x0,
  0x0,
  0x0,
},

/* for sampling rate 8 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 11.025 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 12 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 16 khz */
{
 0,0,
AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 22.050 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},
/* for sampling rate 24 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 32 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 44.1 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

/* for sampling rate 48 khz */
{
 0,0,
 AUDPREPROC_IIR_FILTER_NUM,
/* Band NCoeff  */
 COEFF(0x4068, 0x1d6f), COEFF(0x8218, 0x5c25), COEFF(0x3d9f, 0x1f28),
 COEFF(0x4119, 0x47df), COEFF(0x8436, 0x5aef), COEFF(0x3b24, 0xe51b),
 COEFF(0x41ca, 0x6229), COEFF(0x875b, 0xea73), COEFF(0x3816, 0x3449),
 COEFF(0x44bc, 0x5515), COEFF(0x9a00, 0xbf27), COEFF(0x2b12, 0x2f1e),
/* Band MCoeff  */
 COEFF(0x8218, 0x5c25), COEFF(0x3e07, 0x3cf0),
 COEFF(0x8436, 0x5aef), COEFF(0x3c3e, 0x2d37),
 COEFF(0x875b, 0xea73), COEFF(0x39e0, 0x9695),
 COEFF(0x9a00, 0xbf27), COEFF(0x2fce, 0x8435),
/* Shift factor */
 0x0002,
 0x0002,
 0x0002,
 0x0002,
/* channel selection */
 AUDPREPROC_IIR_FILTER_PAN_LEFT,
 AUDPREPROC_IIR_FILTER_PAN_RIGHT,
 AUDPREPROC_IIR_FILTER_PAN_BOTH,
 AUDPREPROC_IIR_FILTER_PAN_BOTH
},

};

#define CODEC_TYPE_PCM 0

// ----------------------------------------------------------------------------


class AudioHardware : public  AudioHardwareBase
{
    class AudioStreamOutMSM72xx;
    class AudioStreamInMSM72xx;

public:
                        AudioHardware();
    virtual             ~AudioHardware();
    virtual status_t    initCheck();
    virtual status_t    standby();

    virtual status_t    setVoiceVolume(float volume);
    virtual status_t    setMasterVolume(float volume);

    // mic mute
    virtual status_t    setMicMute(bool state);
    virtual status_t    getMicMute(bool* state);

    // Temporary interface, do not use
    // TODO: Replace with a more generic key:value get/set mechanism
    virtual status_t    setParameter(const char *key, const char *value);

    // create I/O streams
    virtual AudioStreamOut* openOutputStream(
                                int format=0,
                                int channelCount=0,
                                uint32_t sampleRate=0, 
				                status_t *status=0);

    virtual AudioStreamIn* openInputStream(
                                int format,
                                int channelCount,
                                uint32_t sampleRate,
                                status_t *status,
                                AudioSystem::audio_in_acoustics acoustics,
                                int audiosourcetype); // Added AudioSourceType

            void        closeOutputStream(AudioStreamOutMSM72xx* out);
            void        closeInputStream(AudioStreamInMSM72xx* in);

protected:
    virtual status_t    doRouting();
    virtual status_t    dump(int fd, const Vector<String16>& args);

private:
    
    status_t    standby_nosync();
    status_t    checkStandby();
    status_t    doAudioRouteOrMute(uint32_t device);
    status_t    setMicMute_nosync(bool state);
    status_t    checkMicMute();
    status_t    dumpInternals(int fd, const Vector<String16>& args);

    class AudioStreamOutMSM72xx : public AudioStreamOut {
    public:
                            AudioStreamOutMSM72xx();
        virtual             ~AudioStreamOutMSM72xx();
                status_t    set(AudioHardware* mHardware,
                                int format,
                                int channelCount,
                                uint32_t sampleRate);
        virtual uint32_t    sampleRate() const { return 44100; }
        // must be 32-bit aligned - driver only seems to like 4800
        virtual size_t      bufferSize() const { return 4800; }
        virtual int         channelCount() const { return 2; }
        virtual int         format() const { return AudioSystem::PCM_16_BIT; }
		
		/**
		 * return the audio hardware driver latency in milli seconds.
		 */
		virtual uint32_t	latency() const { return 1; }

        virtual status_t    setVolume(float volume) { return INVALID_OPERATION; }
        virtual ssize_t     write(const void* buffer, size_t bytes);
                status_t    standby();
        virtual status_t    dump(int fd, const Vector<String16>& args);

    private:
                AudioHardware* mHardware;
                int         mFd;
                int         mStartCount;
                int         mRetryCount;
    };

    class AudioStreamInMSM72xx : public AudioStreamIn {
    public:
                            AudioStreamInMSM72xx();
        virtual             ~AudioStreamInMSM72xx();
                status_t    set(AudioHardware* mHardware,
                                int format,
                                int channelCount,
                                uint32_t sampleRate,
                                int audiosourcetype); // Added Source type
    #ifdef SURF8K
	virtual size_t      bufferSize() const { return 80; }
    #else
        virtual size_t      bufferSize() const { return mInputBufferSize; }
    #endif
        virtual int         channelCount() const { return 1; }
        virtual int         format() const { return mStreamFormat; }
        virtual uint32_t    sampleRate() { return 8000; }
        virtual status_t    setGain(float gain) { return INVALID_OPERATION; }
        virtual ssize_t     read(void* buffer, ssize_t bytes);
        virtual status_t    dump(int fd, const Vector<String16>& args);
		
		/**
		 * Put the audio hardware input into standby mode. Returns
		 * status based on include/utils/Errors.h
		 */
		virtual status_t	standby();

    private:
                AudioHardware* mHardware;
                int         mFd;
                bool        mRecordEnabled;
                int         mRetryCount;
		int         mStreamFormat;
		int         mInputBufferSize;
    };

            Mutex       mLock;
            bool        mInit;
            bool        mStandby;
            bool        mOutputStandby;
            bool        mMicMute;
            bool        mBluetoothNrec;
            uint32_t    mBluetoothId;
            AudioStreamOutMSM72xx*  mOutput;
            AudioStreamInMSM72xx*   mInput;

            msm_snd_endpoint *mSndEndpoints;
            int mNumSndEndpoints;
            int m7xsnddriverfd;
};

// ----------------------------------------------------------------------------

}; // namespace android

#endif // ANDROID_AUDIO_HARDWARE_MSM72XX_H
