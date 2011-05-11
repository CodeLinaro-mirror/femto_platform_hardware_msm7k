/*
** Copyright 2010, The Android Open-Source Project
** Copyright (c) 2011, Code Aurora Forum. All rights reserved.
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

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>

#include "alsa_audio.h"

#define ID_RIFF 0x46464952
#define ID_WAVE 0x45564157
#define ID_FMT  0x20746d66
#define ID_DATA 0x61746164

#define FORMAT_PCM 1

static struct wav_header hdr;
static int fd;
struct pcm *pcm;
static debug;
struct wav_header {
    uint32_t riff_id;
    uint32_t riff_sz;
    uint32_t riff_fmt;
    uint32_t fmt_id;
    uint32_t fmt_sz;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;       /* sample_rate * num_channels * bps / 8 */
    uint16_t block_align;     /* num_channels * bps / 8 */
    uint16_t bits_per_sample;
    uint32_t data_id;
    uint32_t data_sz;
};

static int set_params(struct pcm *pcm)
{
     struct snd_pcm_hw_params *params;
     struct snd_pcm_sw_params *sparams;

     unsigned long periodSize, bufferSize, reqBuffSize;
     unsigned int periodTime, bufferTime;
     unsigned int requestedRate = pcm->rate;

     params = (struct snd_pcm_hw_params*) calloc(1, sizeof(struct snd_pcm_hw_params));
     if (!params) {
          fprintf(stderr,"Failed to allocate ALSA hardware parameters!");
          return -1;
     }

     param_init(params);

     param_set_mask(params, SNDRV_PCM_HW_PARAM_ACCESS,
                    (pcm->flags & PCM_MMAP)? SNDRV_PCM_ACCESS_MMAP_INTERLEAVED : SNDRV_PCM_ACCESS_RW_INTERLEAVED);
     param_set_mask(params, SNDRV_PCM_HW_PARAM_FORMAT,
                    SNDRV_PCM_FORMAT_S16_LE);
     param_set_mask(params, SNDRV_PCM_HW_PARAM_SUBFORMAT,
                    SNDRV_PCM_SUBFORMAT_STD);
     param_set_min(params, SNDRV_PCM_HW_PARAM_PERIOD_TIME, 1000);
     param_set_int(params, SNDRV_PCM_HW_PARAM_SAMPLE_BITS, 16);
     param_set_int(params, SNDRV_PCM_HW_PARAM_FRAME_BITS,
                    pcm->channels - 1 ? 32 : 16);
     param_set_int(params, SNDRV_PCM_HW_PARAM_CHANNELS,
                    pcm->channels);
     param_set_int(params, SNDRV_PCM_HW_PARAM_RATE, pcm->rate);

     param_set_hw_refine(pcm, params);

     if (param_set_hw_params(pcm, params)) {
         fprintf(stderr,"cannot set hw params");
         return -22;
     }
     if (debug)
          param_dump(params);

     pcm->buffer_size = pcm_buffer_size(params);
     pcm->period_size = pcm_period_size(params);
     pcm->period_cnt = pcm->buffer_size/pcm->period_size;
     if (debug) {
        fprintf (stderr,"period_size (%d)", pcm->period_size);
        fprintf (stderr," buffer_size (%d)", pcm->buffer_size);
        fprintf (stderr," period_cnt  (%d)\n", pcm->period_cnt);
     }
     free(params);
     sparams = (struct snd_pcm_sw_params*) calloc(1, sizeof(struct snd_pcm_sw_params));
     if (!sparams) {
         fprintf(stderr,"Failed to allocate ALSA software parameters!\n");
         return -1;
     }
    sparams->tstamp_mode = SNDRV_PCM_TSTAMP_NONE;
    sparams->period_step = 1;
    sparams->avail_min = (pcm->flags & PCM_MONO) ? pcm->period_size/2 : pcm->period_size/4;
    sparams->start_threshold = (pcm->flags & PCM_MONO) ? pcm->period_size/2 : pcm->period_size/4;
    sparams->stop_threshold = (pcm->flags & PCM_MONO) ? pcm->buffer_size/2 : pcm->buffer_size/4;
    sparams->xfer_align = (pcm->flags & PCM_MONO) ? pcm->period_size/2 : pcm->period_size/4; /* needed for old kernels */
    sparams->silence_size = 0;
    sparams->silence_threshold = 0;

    if (param_set_sw_params(pcm, sparams)) {
         fprintf(stderr, "cannot set sw params");
         return -22;
    }
    if (debug) {
        fprintf (stderr,"avail_min (%d)\n", sparams->avail_min);
        fprintf (stderr,"start_threshold (%d)\n", sparams->start_threshold);
        fprintf (stderr,"stop_threshold (%d)\n", sparams->stop_threshold);
        fprintf (stderr,"xfer_align (%d)\n", sparams->xfer_align);
    }
    return 0;

}

int record_file(unsigned rate, unsigned channels, int fd, unsigned count,  unsigned flags, const char *device)
{
    unsigned avail, xfer, bufsize;
    char *data, *next;
    int r;

    flags |= PCM_IN;

    if (channels == 1)
        flags |= PCM_MONO;
    else
        flags |= PCM_STEREO;

    //pcm = pcm_open(flags);
    pcm = pcm_open(flags, device);
    if (!pcm_ready(pcm)) {
        pcm_close(pcm);
        goto fail;
    }
    pcm->channels = channels;
    pcm->rate = rate;
    pcm->flags = flags;
    if (set_params(pcm)) {
        fprintf(stderr, "params setting failed\n");
        pcm_close(pcm);
        return -EINVAL;
    }
    if (flags & PCM_MMAP) {
        fprintf(stderr,"Mmap is not supported yet\n");
        return -EPERM;
    }

    bufsize = pcm->period_size;

    data = malloc(bufsize);
    if (!data) {
        fprintf(stderr,"could not allocate %d bytes\n", bufsize);
        return -1;
    }

    while (!pcm_read(pcm, data, bufsize)) {
        if (write(fd, data, bufsize) != bufsize) {
            fprintf(stderr,"could not write %d bytes\n", bufsize);
            return -1;
        }
        hdr.data_sz += bufsize;
    }

    close(fd);
    pcm_close(pcm);
    return hdr.data_sz;

fail:
    fprintf(stderr,"pcm error: %s\n", pcm_error(pcm));
    return -1;
}

int rec_wav(const char *fg, const char *device, int rate, int ch, const char *fn)
{
    unsigned flag = 0;
    char *dump;
    int i = 0;
    fd = open(fn, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (fd < 0) {
        fprintf(stderr, "arec: cannot open '%s'\n", fn);
        return -1;
    }
    memset(&hdr, 0, sizeof(struct wav_header));
    hdr.riff_id = ID_RIFF;
    hdr.riff_sz = sizeof(struct wav_header);
    hdr.riff_fmt = ID_WAVE;
    hdr.fmt_id = ID_FMT;
    hdr.fmt_sz = 16;
    hdr.audio_format = FORMAT_PCM;
    hdr.num_channels = ch;
    hdr.sample_rate = rate;
    hdr.byte_rate = (rate * ((ch - 1)? 32: 16)/8);
    hdr.block_align = ((ch - 1)? 32: 16)/8;
    hdr.bits_per_sample = (ch - 1)? 32: 16;
    hdr.data_id = ID_DATA;
    hdr.data_sz = 0;

    if (write(fd, &hdr, sizeof(hdr)) != sizeof(hdr)) {
        if (debug)
            fprintf(stderr, "arec: cannot write header\n");
        return -1;
    }
    dump = &hdr;
    for (i = 0 ; i < 44; i++)
        fprintf(stderr," byte(%d) = 0x%02x\n", i, *dump++);
    //return 0;
    if (debug)
        fprintf(stderr,"arec: %d ch, %d hz, %d bit, %s\n",
            hdr.num_channels, hdr.sample_rate, hdr.bits_per_sample,
            hdr.audio_format == FORMAT_PCM ? "PCM" : "unknown");

    if (!strcmp(fg, "M")) {
        flag = PCM_MMAP;
    } else if (!strcmp(fg, "N")) {
        flag = PCM_NMMAP;
    }
    return record_file(hdr.sample_rate, hdr.num_channels, fd, hdr.data_sz, flag, device);
}

static void signal_handler(int sig)
{
    if (pcm && sig != SIGABRT)
        pcm_close(pcm);

    lseek(fd, 0, SEEK_SET);
    if (write(fd, &hdr, sizeof(hdr)) != sizeof(hdr)) {
        if (debug)
            fprintf(stderr, "arec: cannot write header\n");
    }

    if (fd > 1) {
        close(fd);
        fd = -1;
    }
    pcm = NULL;
}

int main(int argc, char **argv)
{
    int rate;
    int ch;
    if (argc != 7) {
        fprintf(stderr,"usage: arec <debugon/debugoff> <M/N> <hw:c:d> <sample_rate> <channels> <file>\n");
        return -1;
    }
    debug = strcmp(argv[1], "debugoff");
    rate = atoi(argv[4]);
    ch = atoi(argv[5]);
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGABRT, signal_handler);

    return rec_wav(argv[2], argv[3], rate, ch, argv[6]);
}

