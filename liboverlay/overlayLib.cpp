/*
 * Copyright (C) 2008 The Android Open Source Project
 * Copyright (c) 2010-2011, Code Aurora Forum. All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "overlayLib.h"
#include "gralloc_priv.h"

#define INTERLACE_MASK 0x80
#define DEBUG_OVERLAY true

using android::sp;
using gralloc::IMemAlloc;
using gralloc::IonController;
using gralloc::alloc_data;
/* Helper functions */

static inline int ALIGN(int value, int align) {
    //if align = 0, return the value. Else, do alignment.
    return align ? ((((value - 1) / align) + 1) * align) : value;
}
int overlay::get_mdp_format(int format) {
    switch (format) {
    case HAL_PIXEL_FORMAT_RGBA_8888 :
        return MDP_RGBA_8888;
    case HAL_PIXEL_FORMAT_BGRA_8888:
        return MDP_BGRA_8888;
    case HAL_PIXEL_FORMAT_RGB_565:
        return MDP_RGB_565;
    case HAL_PIXEL_FORMAT_RGBX_8888:
        return MDP_RGBX_8888;
    case HAL_PIXEL_FORMAT_YCbCr_422_SP:
        return MDP_Y_CBCR_H2V1;
    case HAL_PIXEL_FORMAT_YCbCr_420_SP:
        return MDP_Y_CBCR_H2V2;
    case HAL_PIXEL_FORMAT_YCrCb_420_SP:
        return MDP_Y_CRCB_H2V2;
    case HAL_PIXEL_FORMAT_YCbCr_420_SP_TILED:
        return MDP_Y_CRCB_H2V2_TILE;
    }
    return -1;
}

int overlay::get_size(int format, int w, int h) {
    int size, aligned_height, pitch;

    size = w * h;
    switch (format) {
    case MDP_RGBA_8888:
    case MDP_BGRA_8888:
    case MDP_RGBX_8888:
        size *= 4;
        break;
    case MDP_RGB_565:
    case MDP_Y_CBCR_H2V1:
        size *= 2;
        break;
    case MDP_Y_CBCR_H2V2:
    case MDP_Y_CRCB_H2V2:
        size = (size * 3) / 2;
        break;
    case MDP_Y_CRCB_H2V2_TILE:
        aligned_height = ALIGN(h , 32);
        pitch = ALIGN(w, 128);
        size = pitch * aligned_height;
        size = ALIGN(size, 8192);

        aligned_height = ALIGN(h >> 1, 32);
        size += pitch * aligned_height;
        size = ALIGN(size, 8192);
        break;
    default:
        return 0;
    }
    return ALIGN(size, 4096);
}

int overlay::get_mdp_orientation(int rotation, int flip) {
    switch(flip) {
    case HAL_TRANSFORM_FLIP_V:
        switch(rotation) {
        case 0: return MDP_FLIP_UD;
        case HAL_TRANSFORM_ROT_90:  return (MDP_ROT_90 | MDP_FLIP_LR);
        default: return -1;
        break;
        }
    break;
    case HAL_TRANSFORM_FLIP_H:
        switch(rotation) {
        case 0: return MDP_FLIP_LR;
        case HAL_TRANSFORM_ROT_90:  return (MDP_ROT_90 | MDP_FLIP_UD);
        default: return -1;
        break;
        }
    break;
    default:
        switch(rotation) {
        case 0: return MDP_ROT_NOP;
        case HAL_TRANSFORM_ROT_90:  return MDP_ROT_90;
        case HAL_TRANSFORM_ROT_180: return MDP_ROT_180;
        case HAL_TRANSFORM_ROT_270: return MDP_ROT_270;
        default: return -1;
        break;
        }
    break;
    }
    return -1;
}

// This function normalizes the crop values to be all even
void overlay::normalize_crop(uint32_t& xy, uint32_t& wh) {

    if (xy & 0x0001) {
        // x or y is odd, increment it's value
        xy += 1;
        // Since we've incremented x(y), we need to decrement
        // w(h) accordingly
        if (wh & 0x0001) {
            // w or h is odd, decrement it by 1, to make it even
            EVEN_OUT(wh);
        } else {
            // w(h) is already even, hence we decrement by 2
            wh -=2;
        }
    } else {
        EVEN_OUT(wh);
    }
}

#define LOG_TAG "OverlayLIB"
void overlay::dump(mdp_overlay& mOVInfo) {
    if (!DEBUG_OVERLAY)
        return;
    LOGE("mOVInfo:");
    LOGE("src: width %d height %d format %s", mOVInfo.src.width,
        mOVInfo.src.height, getFormatString(mOVInfo.src.format));
    LOGE("src_rect: x %d y %d w %d h %d", mOVInfo.src_rect.x,
        mOVInfo.src_rect.y, mOVInfo.src_rect.w, mOVInfo.src_rect.h);
    LOGE("dst_rect: x %d y %d w %d h %d", mOVInfo.dst_rect.x,
        mOVInfo.dst_rect.y, mOVInfo.dst_rect.w, mOVInfo.dst_rect.h);
    LOGE("z_order %d is_fg %d alpha %d transp_mask %d flags 0x%x id %d",
        mOVInfo.z_order, mOVInfo.is_fg, mOVInfo.alpha, mOVInfo.transp_mask,
        mOVInfo.flags, mOVInfo.id);
}

void overlay::dump(msm_rotator_img_info& mRotInfo) {
    if (!DEBUG_OVERLAY)
        return;
    LOGE("mRotInfo:");
    LOGE("session_id %d dst_x %d dst_y %d rotations %d enable %d",
        mRotInfo.session_id, mRotInfo.dst_x, mRotInfo.dst_y,
        mRotInfo.rotations, mRotInfo.enable);
    LOGE("src: width %d height %d format %s", mRotInfo.src.width,
        mRotInfo.src.height, getFormatString(mRotInfo.src.format));
    LOGE("dst: width %d height %d format %s", mRotInfo.dst.width,
        mRotInfo.dst.height, getFormatString(mRotInfo.src.format));
    LOGE("src_rect: x %d y %d w %d h %d", mRotInfo.src_rect.x,
        mRotInfo.src_rect.y, mRotInfo.src_rect.w, mRotInfo.src_rect.h);
}

const char* overlay::getFormatString( int format){
    static const char* formats[] = {
             "MDP_RGB_565",
             "MDP_XRGB_8888",
             "MDP_Y_CBCR_H2V2",
             "MDP_ARGB_8888",
             "MDP_RGB_888",
             "MDP_Y_CRCB_H2V2",
             "MDP_YCRYCB_H2V1",
             "MDP_Y_CRCB_H2V1",
             "MDP_Y_CBCR_H2V1",
             "MDP_RGBA_8888",
             "MDP_BGRA_8888",
             "MDP_RGBX_8888",
             "MDP_Y_CRCB_H2V2_TILE",
             "MDP_Y_CBCR_H2V2_TILE",
             "MDP_Y_CR_CB_H2V2",
             "MDP_Y_CB_CR_H2V2",
             "MDP_IMGTYPE_LIMIT",
             "MDP_BGR_565",
             "MDP_FB_FORMAT",
             "MDP_IMGTYPE_LIMIT2"
        };
    return formats[format];
}

static void reportError(const char* message) {
    LOGE( "%s: %s", message, strerror(errno));
}

using namespace overlay;

ZOrderManager* ZOrderManager::mInstance = 0;

int ZOrderManager::getZ(){

    Mutex::Autolock objLock(mObjMutex);
    for (int pipe = 0; pipe < NUM_CHANNELS; pipe++) {
        if (!mInUse[pipe]) {
            mInUse[pipe] = true;
            return pipe;
        }
    }
    LOGE("No pipes free at this point");
    return NO_PIPE;
}

void ZOrderManager::decZ(int channel){
   Mutex::Autolock objLock(mObjMutex);
   LOG_ASSERT(!mInUse[channel],"trying to close a closed channel");
   mInUse[channel] = false;
}

bool ZOrderManager::peekZ(int channel) const {
    if (mInUse[channel])
        return false;
    return true;
}

bool overlay::isHDMIConnected () {
    char value[PROPERTY_VALUE_MAX];
    property_get("hw.hdmiON", value, "0");
    int isHDMI = atoi(value);
    return isHDMI ? true : false;
}

bool overlay::is3DTV() {
    char is3DTV = '0';
    FILE *fp = fopen(EDID_3D_INFO_FILE, "r");
    if (fp) {
        fread(&is3DTV, 1, 1, fp);
        fclose(fp);
    }
    LOGI("3DTV EDID flag: %d", is3DTV);
    return (is3DTV == '0') ? false : true;
}

bool overlay::isPanel3D() {
    int fd = open("/dev/graphics/fb0", O_RDWR, 0);
    if (fd < 0) {
        reportError("Can't open framebuffer 0");
        return false;
    }
    fb_fix_screeninfo finfo;
    if (ioctl(fd, FBIOGET_FSCREENINFO, &finfo) == -1) {
        reportError("FBIOGET_FSCREENINFO on fb0 failed");
        close(fd);
        fd = -1;
        return false;
    }
    close(fd);
    return (FB_TYPE_3D_PANEL == finfo.type) ? true : false;
}

bool overlay::usePanel3D() {
    if(!isPanel3D())
        return false;
    char value[PROPERTY_VALUE_MAX];
    property_get("persist.user.panel3D", value, "0");
    int usePanel3D = atoi(value);
    return usePanel3D ? true : false;
}

bool overlay::send3DInfoPacket (unsigned int format3D) {
    FILE *fp = fopen(FORMAT_3D_FILE, "wb");
    if (fp) {
        fprintf(fp, "%d", format3D);
        fclose(fp);
        fp = NULL;
        return true;
    }
    LOGE("%s: no sysfs entry for setting 3d mode!", __FUNCTION__);
    return false;
}

bool overlay::enableBarrier (unsigned int orientation) {
    FILE *fp = fopen(BARRIER_FILE, "wb");
    if (fp) {
        fprintf(fp, "%d", orientation);
        fclose(fp);
        fp = NULL;
        return true;
    }
    LOGE("%s: no sysfs entry for enabling barriers on 3D panel!", __FUNCTION__);
    return false;
}

unsigned int overlay::getOverlayConfig (unsigned int format3D, bool poll,
                                                               bool isHDMI) {
    bool isTV3D = false;
    unsigned int curState = 0;
    if (poll)
        isHDMI = overlay::isHDMIConnected();
    if (isHDMI) {
        LOGD("%s: HDMI connected... checking the TV type", __FUNCTION__);
        if (format3D) {
            isTV3D = is3DTV();
            if (isTV3D)
                curState = OV_3D_VIDEO_3D_TV;
            else
                curState = OV_3D_VIDEO_2D_TV;
        } else
            curState = OV_2D_VIDEO_ON_TV;
    } else {
        LOGD("%s: HDMI not connected...", __FUNCTION__);
        if(format3D) {
            bool use3DPanel = usePanel3D();
            if (use3DPanel)
                curState = OV_3D_VIDEO_3D_PANEL;
            else
                curState = OV_3D_VIDEO_2D_PANEL;
        }
        else
            curState = OV_2D_VIDEO_ON_PANEL;
    }
    return curState;
}

/* clears any VG pipes allocated to the fb devices */
int overlay::initOverlay() {
    char const* const device_template = "/dev/graphics/fb%u";
    msmfb_mixer_info_req  req;
    mdp_mixer_info *minfo = NULL;
    char name[64];
    int fd = -1;
    for(int i = 0; i < NUM_FB_DEVICES; i++) {
        snprintf(name, 64, device_template, i);
        fd = open(name, O_RDWR, 0);
        if(fd < 0) {
           LOGE("cannot open framebuffer(%d)", i);
           return -1;
        }
        //Get the mixer configuration */
        req.mixer_num = i;
        if (ioctl(fd, MSMFB_MIXER_INFO, &req) == -1) {
            LOGE("ERROR: MSMFB_MIXER_INFO ioctl failed");
            close(fd);
            return -1;
        }
        minfo = req.info;
        for (int j = 0; j < req.cnt; j++) {
            LOGD("ndx=%d num=%d z_order=%d", minfo->pndx, minfo->pnum,
                                             minfo->z_order);
            // except the RGB base layer with z_order of -1, clear any
            // other pipes connected to mixer.
            if((minfo->z_order) != -1) {
                int index = minfo->pndx;
                LOGD("Unset overlay with index: %d at mixer %d", index, i);
                if(ioctl(fd, MSMFB_OVERLAY_UNSET, &index) == -1) {
                    LOGE("ERROR: MSMFB_OVERLAY_UNSET failed");
                    close(fd);
                    return -1;
                }
            }
            minfo++;
        }
        close(fd);
        fd = -1;
    }
    return 0;
}

Overlay::Overlay() : mChannelUP(false), mHDMIConnected(false), mS3DFormat(0),
                mState(-1), mSrcWidth(0), mSrcHeight(0) {
    mOVBufferInfo.width = mOVBufferInfo.height = 0;
    mOVBufferInfo.format = 0;
}

Overlay::~Overlay() {
    closeChannel();
}

bool Overlay::setReconfigurationInfo(eReconfigStatus reconfigStatus,
                              int w, int h, int format,
                              const overlay_rect crop, const overlay_rect destination,
                              const overlay_play_info& playInfo, int orientation)
{
    LOGD("setReconfigurationInfo E");
    if (!mChannelUP) {
        LOGE("%s: cannot reconfigure on a close overlay channel", __func__);
        return false;
    }

    format = COLOR_FORMAT(format);
    if (mReconfiguration.setupReconfigBuffer(reconfigStatus, w, h, format,
                                                playInfo) != NO_ERROR) {
        LOGE("%s: setReconfigurationStatus failed", __func__);
        return false;
    }

    if (RECONFIG_OFF == reconfigStatus) {
        return true;
    }

    // Update the overlay source
    if (!updateOverlaySource(w, h, format, orientation, true, UPDATE_RECONFIG_REQUEST)) {
        LOGE("%s: updateOverlaySource failed", __func__);
        return false;
    }

    // Set the parameter
    if (!setParameter(OVERLAY_TRANSFORM, orientation)) {
        LOGE("%s: setParameter failed", __func__);
        return false;
    }

    // Set the crop
    if (!setCrop(crop.x, crop.y, crop.w, crop.h)) {
        LOGE("%s: setCrop failed", __func__);
        return false;
    }

    // Set the position
    if (!setPosition(destination.x, destination.y, destination.w, destination.h)) {
        LOGE("%s: setPosition failed", __func__);
        return false;
    }

    LOGD("setReconfigurationInfo X with no error");
    return true;
}

int Overlay::getFBWidth(int channel) const {
    return objOvCtrlChannel[channel].getFBWidth();
}

int Overlay::getFBHeight(int channel) const {
    return objOvCtrlChannel[channel].getFBHeight();
}

bool Overlay::startChannel(int w, int h, int format, int fbnum,
                              bool norot, bool uichannel,
                              unsigned int format3D, int channel,
                              bool waitVsync, int num_buffers) {
    int zorder = 0;
    mSrcWidth = w;
    mSrcHeight = h;
    if (format3D)
        zorder = channel;
    if (mState == -1)
        mState = OV_UI_MIRROR_TV;
    mChannelUP = objOvCtrlChannel[channel].startControlChannel(w, h, format,
                           fbnum, norot, uichannel, format3D, zorder, waitVsync);
    if (!mChannelUP) {
        LOGE("startChannel for fb%d failed", fbnum);
        return mChannelUP;
    }
    return objOvDataChannel[channel].startDataChannel(objOvCtrlChannel[channel],
                                         fbnum, norot, uichannel, num_buffers);
}

bool Overlay::closeChannel() {
    if (!mChannelUP)
        return true;

    if(mS3DFormat) {
        if (mHDMIConnected)
            overlay::send3DInfoPacket(0);
        else if (mState == OV_3D_VIDEO_3D_PANEL)
            enableBarrier(0);
    }
    for (int i = 0; i < NUM_CHANNELS; i++) {
        objOvCtrlChannel[i].closeControlChannel();
        objOvDataChannel[i].closeDataChannel();
    }
    mReconfiguration.resetReconfigurationStatus();
    mReconfiguration.closeRotator();

    mChannelUP = false;
    mHDMIConnected = false;
    mS3DFormat = 0;
    mOVBufferInfo.width = 0;
    mOVBufferInfo.height = 0;
    mOVBufferInfo.format = 0;
    mState = -1;
    return true;
}

bool Overlay::closeHDMIChannel() {
    switch (mState) {
        case OV_2D_VIDEO_ON_PANEL:
        case OV_3D_VIDEO_2D_PANEL:
        case OV_3D_VIDEO_3D_PANEL:
            break;
        case OV_3D_VIDEO_3D_TV:
            if (!objOvCtrlChannel[VG0_PIPE].isChannelUP())
                return true;
            objOvCtrlChannel[VG0_PIPE].closeControlChannel();
            objOvDataChannel[VG0_PIPE].closeDataChannel();
        case OV_2D_VIDEO_ON_TV:
        case OV_3D_VIDEO_2D_TV:
            if (!objOvCtrlChannel[VG1_PIPE].isChannelUP())
                return true;
            objOvCtrlChannel[VG1_PIPE].closeControlChannel();
            objOvDataChannel[VG1_PIPE].closeDataChannel();
            break;
        default:
            LOGE("%s: Unknown State", __func__);
            return false;
            break;
    }
    return true;
}

bool Overlay::getPosition(int& x, int& y, uint32_t& w, uint32_t& h, int channel) {
    if (mS3DFormat)
        return false;
    return objOvCtrlChannel[channel].getPosition(x, y, w, h);
}

bool Overlay::getOrientation(int& orientation, int channel) const {
    return objOvCtrlChannel[channel].getOrientation(orientation);
}

bool Overlay::setPosition(int x, int y, uint32_t w, uint32_t h) {
    bool ret = false;
    overlay_rect rect;
    switch (mState) {
    case OV_UI_MIRROR_TV:
    case OV_2D_VIDEO_ON_PANEL:
    case OV_3D_VIDEO_2D_PANEL:
        return setChannelPosition(x, y, w, h, VG0_PIPE);
        break;
    case OV_2D_VIDEO_ON_TV:
        objOvCtrlChannel[VG1_PIPE].getAspectRatioPosition(mSrcWidth, mSrcHeight,
                                                            &rect);
        setChannelPosition(rect.x, rect.y, rect.w, rect.h, VG1_PIPE);
        return setChannelPosition(x, y, w, h, VG0_PIPE);
        break;
    case OV_3D_VIDEO_3D_PANEL:
        for (int i = 0; i < NUM_CHANNELS; i++) {
            if (!objOvCtrlChannel[i].useVirtualFB()) {
                LOGE("%s: failed virtual fb for channel %d", __FUNCTION__, i);
                return false;
            }
            objOvCtrlChannel[i].getPositionS3D(i, 0x1, &rect);
            if(!setChannelPosition(rect.x, rect.y, rect.w, rect.h, i)) {
                LOGE("%s: failed for channel %d", __FUNCTION__, i);
                return false;
            }
        }
        break;
    case OV_3D_VIDEO_2D_TV:
    case OV_3D_VIDEO_3D_TV:
        for (int i = 0; i < NUM_CHANNELS; i++) {
            ret = objOvCtrlChannel[i].getPositionS3D(i, mS3DFormat, &rect);
            if (!ret)
                ret = setChannelPosition(x, y, w, h, i);
            else
                ret = setChannelPosition(rect.x, rect.y, rect.w, rect.h, i);
            if (!ret) {
                LOGE("%s: failed for channel %d", __FUNCTION__, i);
                return ret;
            }
        }
        break;
    default:
        break;
    }
    return true;
}

bool Overlay::setChannelPosition(int x, int y, uint32_t w, uint32_t h, int channel) {
    return objOvCtrlChannel[channel].setPosition(x, y, w, h);
}

bool Overlay::updateOverlaySource(int w, int h, int format, int orientation,
                                  bool waitVsync, int requestType) {
    bool ret = false, geometryChange = true, flagsChange = true;
    int flags = objOvCtrlChannel[VG0_PIPE].getFlags();

    if ((w == mOVBufferInfo.width) &&
        (h == mOVBufferInfo.height) &&
        (format == mOVBufferInfo.format))
        geometryChange = false;

    bool ovWaitVsync = !(flags & MDP_OV_PLAY_NOWAIT);
    if (waitVsync == ovWaitVsync)
        flagsChange = false;

    // Don't return from the reconfig update, because we need to update
    //  the overlay and/or rotator for reconfiguration even if the geometery
    // is the same.
    bool reconfigStateChange = mReconfiguration.getIsStatusChanged();

    if(!geometryChange && !flagsChange && !reconfigStateChange) {
        objOvDataChannel[0].updateDataChannel(0, 0);
        return true;
    }

    // Disable rotation for the HDMI channels
    int orient[2] = {orientation, 0};
    switch(mState) {
        case OV_3D_VIDEO_3D_PANEL:
            orient[1] = orientation;
            break;
        case OV_3D_VIDEO_3D_TV:
            orient[0] = 0;
            break;
        default:
            break;
    }
    if (flagsChange && !geometryChange && !reconfigStateChange) {
        if(objOvCtrlChannel[0].isChannelUP()) {
            objOvCtrlChannel[0].setSource(w, h, format, orientation, waitVsync);
            objOvDataChannel[0].updateDataChannel(0, 0);
        }
        return true;
    }

    int size = get_size(get_mdp_format(format), w, h);
   // Set the overlay source info
    for (int i = 0; i < NUM_CHANNELS; i++) {
        if (objOvCtrlChannel[i].isChannelUP()) {
            if(i == FRAMEBUFFER_1)
                waitVsync = false;
            ret = objOvCtrlChannel[i].updateOverlaySource(w, h, format, orient[i], waitVsync, requestType);
            if (!ret) {
                LOGE("objOvCtrlChannel[%d].updateOverlaySource failed", i);
                return false;
            }

            int updateDataChannel = orientation ? 1:0;
            ret = objOvDataChannel[i].updateDataChannel(updateDataChannel, size);
        }
    }
    if (ret) {
        mOVBufferInfo.width = w; mOVBufferInfo.height = h;
        mOVBufferInfo.format = format;
    } else
        LOGE("%s: updateDataChannel failed for size %d", __FUNCTION__, size);
    return ret;
}

bool Overlay::setSource(uint32_t w, uint32_t h, int format, int orientation,
                        bool hdmiConnected, bool waitVsync, int num_buffers) {
    // Separate the color format from the 3D format.
    // If there is 3D content; the effective format passed by the client is:
    // effectiveFormat = 3D_IN | 3D_OUT | ColorFormat
    bool stateChange = false, ret = true;
    bool isHDMIStateChange = (mHDMIConnected != hdmiConnected) && (mState != -1);
    unsigned int format3D = FORMAT_3D(format);
    int colorFormat = COLOR_FORMAT(format);
    int fIn3D = FORMAT_3D_INPUT(format3D); // MSB 2 bytes are input format
    int fOut3D = FORMAT_3D_OUTPUT(format3D); // LSB 2 bytes are output format
    int newState = mState;
    format3D = fIn3D | fOut3D;
    // Use the same in/out format if not mentioned
    if (!fIn3D) {
        format3D |= fOut3D << SHIFT_3D; //Set the input format
    }
    if (!fOut3D) {
        format3D |= fIn3D >> SHIFT_3D; //Set the output format
    }

    if (isHDMIStateChange || mState == -1) { // we were mirroring UI. Also HDMI state stored was stale
        newState = getOverlayConfig (format3D, false, hdmiConnected);
        stateChange = (mState == newState) ? false : true;
    }
    if (mChannelUP && !stateChange)
        ret = updateOverlaySource(w, h, colorFormat, orientation, waitVsync, UPDATE_REQUEST);

    if (stateChange || !(ret)) {
        mHDMIConnected = hdmiConnected;
        mState = newState;
        mS3DFormat = format3D;
        mOVBufferInfo.width = w; mOVBufferInfo.height = h;
        mOVBufferInfo.format = colorFormat;
        if (mState == OV_3D_VIDEO_2D_PANEL || mState == OV_3D_VIDEO_2D_TV) {
            LOGI("3D content on 2D display: set the output format as monoscopic");
            mS3DFormat = FORMAT_3D_INPUT(format3D) | HAL_3D_OUT_MONOSCOPIC_MASK;
        }
        bool noRot = !orientation;
        switch(mState) {
        case OV_2D_VIDEO_ON_PANEL:
            if(isHDMIStateChange) {
                //close HDMI Only
                objOvCtrlChannel[VG1_PIPE].closeControlChannel();
                objOvDataChannel[VG1_PIPE].closeDataChannel();
                break;
            }
        case OV_3D_VIDEO_2D_PANEL:
            closeChannel();
            noRot = false;
            return startChannel(w, h, colorFormat, FRAMEBUFFER_0, noRot, false,
                               mS3DFormat, VG0_PIPE, waitVsync, num_buffers);
            break;
        case OV_3D_VIDEO_3D_PANEL:
            closeChannel();
            for (int i=0; i<NUM_CHANNELS; i++) {
                if(!startChannel(w, h, colorFormat, FRAMEBUFFER_0, false, false,
                                 mS3DFormat, i, waitVsync, num_buffers)) {
                    LOGE("%s: failed to open channel %d", __FUNCTION__, i);
                    return false;
                }
            }
            break;
        case OV_2D_VIDEO_ON_TV:
            if(isHDMIStateChange) {
                //start only HDMI channel
                noRot = true;
                bool waitForVsync = false;
                if(!startChannel(w, h, colorFormat, FRAMEBUFFER_1, noRot,
                        false, mS3DFormat, VG1_PIPE, waitForVsync, num_buffers)) {
                    LOGE("%s:failed to open channel %d", __func__, VG1_PIPE);
                    return false;
                }
                overlay_rect rect;
                objOvCtrlChannel[VG1_PIPE].getAspectRatioPosition(w, h, &rect);
                return setChannelPosition(rect.x, rect.y, rect.w, rect.h, VG1_PIPE);
            }
        case OV_3D_VIDEO_2D_TV:
            closeChannel();
            for (int i=0; i<NUM_CHANNELS; i++) {
                if (FRAMEBUFFER_1 == i) {
                    //For HDMI - disable rotator and set ignoreFB to false
                    noRot = true;
                    waitVsync = false;
                } else if (FRAMEBUFFER_0 == i) {
                    //For primary - enable rotator
                    noRot = false;
                }
                if(!startChannel(w, h, colorFormat, i, noRot, false, mS3DFormat,
                                 i, waitVsync, num_buffers)) {
                    LOGE("%s: failed to open channel %d", __FUNCTION__, i);
                    return false;
                }
            }
            overlay_rect rect;
            objOvCtrlChannel[VG1_PIPE].getAspectRatioPosition(w, h, &rect);
            return setChannelPosition(rect.x, rect.y, rect.w, rect.h, VG1_PIPE);
            break;
        case OV_3D_VIDEO_3D_TV:
            closeChannel();
            for (int i=0; i<NUM_CHANNELS; i++) {
                if(!startChannel(w, h, colorFormat, FRAMEBUFFER_1, true, false,
                                 mS3DFormat, i, waitVsync, num_buffers)) {
                    LOGE("%s: failed to open channel %d", __FUNCTION__, i);
                    return false;
                }
                send3DInfoPacket(mS3DFormat & OUTPUT_MASK_3D);
            }
            break;
        default:
            break;
        }
    }
    return true;
}

void Overlay::setVisualParam(int8_t paramType, float paramValue) {
    switch (mState) {
    case OV_UI_MIRROR_TV:
    case OV_2D_VIDEO_ON_PANEL:
    case OV_3D_VIDEO_2D_PANEL:
        if(!objOvCtrlChannel[VG0_PIPE].setVisualParam(paramType, paramValue)) {
            LOGE("Failed to set param %d for value %f", paramType, paramValue);
        }
        break;
    case OV_2D_VIDEO_ON_TV:
    case OV_3D_VIDEO_3D_PANEL:
    case OV_3D_VIDEO_2D_TV:
    case OV_3D_VIDEO_3D_TV:
        for (int i=0; i<NUM_CHANNELS; i++) {
            if(!objOvCtrlChannel[i].setVisualParam(paramType, paramValue)) {
                LOGE("Failed to set param %d for value %f", paramType, paramValue);
            }
        }
        break;
    default:
        break;
    }
}

bool Overlay::setCrop(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (!mChannelUP)
        return false;
    overlay_rect rect, inRect;
    inRect.x = x; inRect.y = y; inRect.w = w; inRect.h = h;
    mSrcWidth = w;
    mSrcHeight = h;
    switch (mState) {
    case OV_UI_MIRROR_TV:
    case OV_2D_VIDEO_ON_PANEL:
        return setChannelCrop(x, y, w, h, VG0_PIPE);
        break;
    case OV_3D_VIDEO_2D_PANEL:
        objOvDataChannel[VG0_PIPE].getCropS3D(&inRect, VG0_PIPE, mS3DFormat, &rect);
        return setChannelCrop(rect.x, rect.y, rect.w, rect.h, VG0_PIPE);
        break;
    case OV_2D_VIDEO_ON_TV:
        for (int i=0; i<NUM_CHANNELS; i++) {
            if(!setChannelCrop(x, y, w, h, i)) {
                LOGE("%s: failed for pipe %d", __FUNCTION__, i);
                return false;
            }
        }
        break;
    case OV_3D_VIDEO_3D_PANEL:
    case OV_3D_VIDEO_2D_TV:
    case OV_3D_VIDEO_3D_TV:
        for (int i=0; i<NUM_CHANNELS; i++) {
            objOvDataChannel[i].getCropS3D(&inRect, i, mS3DFormat, &rect);
            if(!setChannelCrop(rect.x, rect.y, rect.w, rect.h, i)) {
                LOGE("%s: failed for pipe %d", __FUNCTION__, i);
                return false;
            }
        }
        break;
    default:
        break;
    }
    return true;
}

bool Overlay::setChannelCrop(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int channel) {
    return objOvDataChannel[channel].setCrop(x, y, w, h);
}

bool Overlay::setParameter(int param, int value) {
    switch (mState) {
    case OV_UI_MIRROR_TV:
    case OV_2D_VIDEO_ON_PANEL:
    case OV_3D_VIDEO_2D_PANEL:
        return objOvCtrlChannel[VG0_PIPE].setParameter(param, value);
        break;
    case OV_2D_VIDEO_ON_TV:
    case OV_3D_VIDEO_2D_TV:
    case OV_3D_VIDEO_3D_TV:
        for (int i=0; i<NUM_CHANNELS; i++) {
            if(!objOvCtrlChannel[i].setParameter(param, value)) {
                LOGE("%s: failed for channel %d", __FUNCTION__, i);
                return false;
            }
        }
        break;
    case OV_3D_VIDEO_3D_PANEL:
        if (param == OVERLAY_TRANSFORM) {
            int barrier = 0;
            switch (value) {
                case HAL_TRANSFORM_ROT_90:
                case HAL_TRANSFORM_ROT_270:
                    barrier = BARRIER_LANDSCAPE;
                    break;
                default:
                    barrier = BARRIER_PORTRAIT;
                    break;
            }
            if(!enableBarrier(barrier))
                LOGE("%s: failed to enable barriers for 3D video", __FUNCTION__);
        }
        for (int i=0; i<NUM_CHANNELS; i++) {
            if(!objOvCtrlChannel[i].setParameter(param, value)) {
                LOGE("%s: failed for channel %d", __FUNCTION__, i);
                return false;
            }
        }
        break;
    default:
        break;
    }
    return true;
}

bool Overlay::setOrientation(int value, int channel) {
    return objOvCtrlChannel[channel].setParameter(OVERLAY_TRANSFORM, value);
}

bool Overlay::setFd(int fd, int channel) {
    return objOvDataChannel[channel].setFd(fd);
}

bool Overlay::queueBuffer(uint32_t offset, int channel) {
    return objOvDataChannel[channel].queueBuffer(offset);
}

// queueBuffer to a particular channel
// used when only HDMI needs to updated when there is a overlay
// failure for the primary panel.
bool Overlay::queueBuffer(buffer_handle_t buffer, int channel) {
    private_handle_t const* hnd = reinterpret_cast
                                   <private_handle_t const*>(buffer);
    const size_t offset = hnd->offset;
    const int fd = hnd->fd;
    switch (mState) {
    case OV_2D_VIDEO_ON_TV:
    case OV_3D_VIDEO_2D_TV:
        if(!queueBuffer(fd, offset, channel)) {
            LOGE("%s: failed for channel %d", __FUNCTION__, channel);
            return false;
        }
        //Wait for HDMI done..
        if(!waitForHdmiVsync(channel)) {
            LOGE(" %s: waitForHdmiVsync failed", __FUNCTION__);
            return false;
        }
        break;
    default:
        LOGE("queueBuffer: invalid state");
        break;
    }
    return true;
}

bool Overlay::waitForHdmiVsync(int channel) {
    return objOvDataChannel[channel].waitForHdmiVsync();
}

bool Overlay::queueBuffer(buffer_handle_t buffer) {
    private_handle_t const* hnd = reinterpret_cast
                                   <private_handle_t const*>(buffer);
    if (!hnd) {
        LOGE("Overlay::queueBuffer invalid handle");
        return false;
    }
    size_t offset = hnd->offset;
    int fd = hnd->fd;

    // If the reconfiguration status is ON, queue the buffer held
    // in the reconfiguration object.
    if (RECONFIG_ON == mReconfiguration.getReconfigStatus()) {
        overlay_play_info info;
        mReconfiguration.getReconfigBuffer(&info);
        fd = info.fd;
        offset = info.offset;
        LOGD("queueBuffer for reconfig fd = %d offset = 0x%x", fd, offset);
    }

    switch (mState) {
    case OV_UI_MIRROR_TV:
    case OV_2D_VIDEO_ON_PANEL:
    case OV_3D_VIDEO_2D_PANEL:
        if(!queueBuffer(fd, offset, VG0_PIPE)) {
            LOGE("%s: failed for channel 0", __FUNCTION__);
            return false;
        }
        break;
    case OV_2D_VIDEO_ON_TV:
    case OV_3D_VIDEO_3D_PANEL:
    case OV_3D_VIDEO_2D_TV:
    case OV_3D_VIDEO_3D_TV:
       // Queue for HDMI first, then primary
       for (int i=NUM_CHANNELS-1; i>=0; i--) {
            if(!queueBuffer(fd, offset, i)) {
                LOGE("%s: failed for channel %d", __FUNCTION__, i);
                return false;
            }
        }
       if (RECONFIG_OFF == mReconfiguration.getReconfigStatus()) {
           //Wait for HDMI done..
           if(!waitForHdmiVsync(VG1_PIPE)) {
               LOGE("%s: waitforHdmiVsync failed", __FUNCTION__);
               return false;
           }
        }
        break;
    default:
        break;
    }
    return true;
}

bool Overlay::queueBuffer(int fd, uint32_t offset, int channel) {
    bool ret = false;
    ret = setFd(fd, channel);
    if(!ret) {
        LOGE("Overlay::queueBuffer channel %d setFd failed", channel);
        return false;
    }
    ret = queueBuffer(offset, channel);
    if(!ret) {
        LOGE("Overlay::queueBuffer channel %d queueBuffer failed", channel);
        return false;
    }
    return ret;
}

OverlayControlChannel::OverlayControlChannel() : mNoRot(false), mFD(-1), mRotFD(-1), mFormat3D(0) {
    memset(&mOVInfo, 0, sizeof(mOVInfo));
    memset(&m3DOVInfo, 0, sizeof(m3DOVInfo));
    memset(&mRotInfo, 0, sizeof(mRotInfo));
    mOVInfo.z_order = NO_PIPE;
}


OverlayControlChannel::~OverlayControlChannel() {
    closeControlChannel();
}

bool OverlayControlChannel::getAspectRatioPosition(int w, int h, overlay_rect *rect)
{
    int width = w, height = h, x, y;
    int fbWidth  = getFBWidth();
    int fbHeight = getFBHeight();
    // width and height for YUV TILE format
    int tempWidth = w, tempHeight = h;
    /* Calculate the width and height if it is YUV TILE format*/
    if(getFormat() == HAL_PIXEL_FORMAT_YCbCr_420_SP_TILED) {
        tempWidth = w - (ALIGN(w, 64) - w);
        tempHeight = h - (ALIGN(h, 32) - h);
    }
    if (width * fbHeight > fbWidth * height) {
        height = fbWidth * height / width;
        EVEN_OUT(height);
        width = fbWidth;
    } else if (width * fbHeight < fbWidth * height) {
        width = fbHeight * width / height;
        EVEN_OUT(width);
        height = fbHeight;
    } else {
        width = fbWidth;
        height = fbHeight;
    }
    /* Scaling of upto a max of 8 times supported */
    if(width >(tempWidth * HW_OVERLAY_MAGNIFICATION_LIMIT)){
        width = HW_OVERLAY_MAGNIFICATION_LIMIT * tempWidth;
    }
    if(height >(tempHeight*HW_OVERLAY_MAGNIFICATION_LIMIT)) {
        height = HW_OVERLAY_MAGNIFICATION_LIMIT * tempHeight;
    }
    if (width > fbWidth) width = fbWidth;
    if (height > fbHeight) height = fbHeight;

    width = width * (1.0f - ActionSafe::getWidthRatio() / 100.0f);
    height = height * (1.0f - ActionSafe::getHeightRatio() / 100.0f);

    x = (fbWidth - width) / 2;
    y = (fbHeight - height) / 2;

    rect->x = x;
    rect->y = y;
    rect->w = width;
    rect->h = height;
    return true;
}

bool OverlayControlChannel::getPositionS3D(int channel, int format, overlay_rect *rect) {
    int wDisp = getFBWidth();
    int hDisp = getFBHeight();
    switch (format & OUTPUT_MASK_3D) {
    case HAL_3D_OUT_SIDE_BY_SIDE_MASK:
        if (channel == VG0_PIPE) {
            rect->x = 0;
            rect->y = 0;
            rect->w = wDisp/2;
            rect->h = hDisp;
        } else {
            rect->x = wDisp/2;
            rect->y = 0;
            rect->w = wDisp/2;
            rect->h = hDisp;
        }
        break;
    case HAL_3D_OUT_TOP_BOTTOM_MASK:
        if (channel == VG0_PIPE) {
            rect->x = 0;
            rect->y = 0;
            rect->w = wDisp;
            rect->h = hDisp/2;
        } else {
            rect->x = 0;
            rect->y = hDisp/2;
            rect->w = wDisp;
            rect->h = hDisp/2;
        }
        break;
    case HAL_3D_OUT_MONOSCOPIC_MASK:
        if (channel == VG1_PIPE) {
            rect->x = 0;
            rect->y = 0;
            rect->w = wDisp;
            rect->h = hDisp;
        }
        else
            return false;
        break;
    case HAL_3D_OUT_INTERLEAVE_MASK:
        break;
    default:
        LOGE("Unsupported 3D output format: 0x%x", format & OUTPUT_MASK_3D);
        break;
    }
    return true;
}

bool OverlayControlChannel::openDevices(int fbnum) {
    if (fbnum < 0)
        return false;

    char const * const device_template =
                       "/dev/graphics/fb%u";
    char dev_name[64];
    snprintf(dev_name, 64, device_template, fbnum);

    mFD = open(dev_name, O_RDWR, 0);
    if (mFD < 0) {
        reportError("Cant open framebuffer");
        return false;
    }

    fb_fix_screeninfo finfo;
    if (ioctl(mFD, FBIOGET_FSCREENINFO, &finfo) == -1) {
        reportError("FBIOGET_FSCREENINFO on fb1 failed");
        close(mFD);
        mFD = -1;
        return false;
    }

    fb_var_screeninfo vinfo;
    if (ioctl(mFD, FBIOGET_VSCREENINFO, &vinfo) == -1) {
        reportError("FBIOGET_VSCREENINFO on fb1 failed");
        close(mFD);
        mFD = -1;
        return false;
    }
    mFBWidth = vinfo.xres;
    mFBHeight = vinfo.yres;
    mFBbpp = vinfo.bits_per_pixel;
    mFBystride = finfo.line_length;

    if (!mNoRot) {
        mRotFD = open("/dev/msm_rotator", O_RDWR, 0);
        if (mRotFD < 0) {
            reportError("Cant open rotator device");
            close(mFD);
            mFD = -1;
            return false;
        }
    }

    return true;
}

bool OverlayControlChannel::setupOverlayRotatorForReconfig(int w, int h,
                                                 int format, int orientation)
{
    bool ret = true;

    LOGD("OverlayControlChannel::setupOverlayRotatorForReconfig E");
    // No orientation, but we have a reconfiguration. Since we store the last
    // buffer in the rotator memory, the input to the overlay is non tiled.
    if (format == MDP_Y_CRCB_H2V2_TILE) {
        mOVInfo.src.width  = (((w-1)/64 +1)*64);
        mOVInfo.src.height = (((h-1)/32 +1)*32);
        mOVInfo.src_rect.x = mOVInfo.src.width - w;
        mOVInfo.src_rect.y = mOVInfo.src.height - h;
        mOVInfo.src.format = MDP_Y_CRCB_H2V2;
    } else {
        mOVInfo.src.width  = w;
        mOVInfo.src.height = h;
        mOVInfo.src_rect.x = 0;
        mOVInfo.src_rect.y = 0;
        mOVInfo.src.format = format;
    }
    mOVInfo.src_rect.w = w;
    mOVInfo.src_rect.h = h;
    mOVInfo.dst_rect.x = 0;
    mOVInfo.dst_rect.y = 0;
    mOVInfo.dst_rect.w = w;
    mOVInfo.dst_rect.h = h;
    mOVInfo.user_data[0] = 0;
    if (w > mFBWidth)
        mOVInfo.dst_rect.w = mFBWidth;
    if (h > mFBHeight)
        mOVInfo.dst_rect.h = mFBHeight;
    mOVInfo.flags &= ~MDP_OV_PLAY_NOWAIT;

    if (orientation != 0) {
        // Rotation case. We need to configure both the rotator and overlay.
        if(format == MDP_Y_CRCB_H2V2_TILE) {
            mRotInfo.src.width =  ALIGN(w, 64);
            mRotInfo.src.height = ALIGN(h, 32);
            mRotInfo.src_rect.w = ALIGN(w, 64);
            mRotInfo.src_rect.h = ALIGN(h, 32);
            mRotInfo.dst.width = ALIGN(w, 64);
            mRotInfo.dst.height = ALIGN(h, 32);
            // The rotator is reading from the reconfiguration buffer whose
            // output format is non-tiled.
            mRotInfo.dst.format = MDP_Y_CRCB_H2V2;
            mRotInfo.src.format = MDP_Y_CRCB_H2V2;
        } else {
            mRotInfo.src.width = w;
            mRotInfo.src.height = h;
            mRotInfo.src_rect.w = w;
            mRotInfo.src_rect.h = h;
            mRotInfo.dst.width = w;
            mRotInfo.dst.height = h;
            mRotInfo.src.format = format;
            mRotInfo.dst.format = format;
        }
        mRotInfo.dst_x = 0;
        mRotInfo.dst_y = 0;
        mRotInfo.src_rect.x = 0;
        mRotInfo.src_rect.y = 0;
        mRotInfo.rotations = 0;
        mRotInfo.enable = 1;
        if (ioctl(mRotFD, MSM_ROTATOR_IOCTL_START, &mRotInfo)) {
            LOGE("setupOverlayRotatorForReconfig, MSM_ROTATOR_IOCTL_START failed ");
            ret = false;
        }
    }

    if (ret && ioctl(mFD, MSMFB_OVERLAY_SET, &mOVInfo)) {
        LOGE("setupOverlayRotatorForReconfig, Overlay set failed");
        ret = false;
    }
    LOGD("OverlayControlChannel::setupOverlayRotatorForReconfig X");
    return ret;
}

bool OverlayControlChannel::setOverlayInformation(int w, int h,
                                  int format, int flags, int zorder,
                                  int requestType) {
    int dst_w, dst_h;

    mOVInfo.src.width  = w;
    mOVInfo.src.height = h;
    mOVInfo.src_rect.x = 0;
    mOVInfo.src_rect.y = 0;
    mOVInfo.dst_rect.x = 0;
    mOVInfo.dst_rect.y = 0;
    if(format == MDP_Y_CRCB_H2V2_TILE) {
        if (mNoRot) {
           mOVInfo.src_rect.w = w - (ALIGN(w, 64) - w);
           mOVInfo.src_rect.h = h - (ALIGN(h, 32) - h);
        } else {
           mOVInfo.src_rect.w = w;
           mOVInfo.src_rect.h = h;
           mOVInfo.src.width  = ALIGN(w, 64);
           mOVInfo.src.height = ALIGN(h, 32);
           mOVInfo.src_rect.x = mOVInfo.src.width - w;
           mOVInfo.src_rect.y = mOVInfo.src.height - h;
        }
    } else {
        mOVInfo.src_rect.w = w;
        mOVInfo.src_rect.h = h;
    }

    mOVInfo.src.format = format;
    dst_w = w;
    dst_h = h;

    if (dst_w > mFBWidth) {
        dst_w = mFBWidth;
        dst_h = dst_h * mFBWidth / w;
    }
    if (dst_h > mFBHeight) {
        dst_h = mFBHeight;
        dst_w = dst_w * mFBHeight / h;
    }
    mOVInfo.dst_rect.w = dst_w;
    mOVInfo.dst_rect.h = dst_h;
    mOVInfo.user_data[0] = 0;

    if (requestType == NEW_REQUEST) {
        mOVInfo.id = MSMFB_NEW_REQUEST;
        mOVInfo.z_order = zorder;
        mOVInfo.alpha = 0xff;
        mOVInfo.transp_mask = 0xffffffff;
    }
    mOVInfo.flags = flags;
    mSize = get_size(format, w, h);
    return true;
}

bool OverlayControlChannel::startOVRotatorSessions(int w, int h,
                                int format, int requestType) {
    bool ret = true;
    if (!mNoRot) {
        mRotInfo.src.format = format;
        mRotInfo.src.width = w;
        mRotInfo.src.height = h;
        mRotInfo.src_rect.w = w;
        mRotInfo.src_rect.h = h;
        mRotInfo.dst.width = w;
        mRotInfo.dst.height = h;
        if(format == MDP_Y_CRCB_H2V2_TILE) {
           mRotInfo.src.width =  ALIGN(w, 64);
           mRotInfo.src.height = ALIGN(h, 32);
           mRotInfo.src_rect.w = ALIGN(w, 64);
           mRotInfo.src_rect.h = ALIGN(h, 32);
           mRotInfo.dst.width = ALIGN(w, 64);
           mRotInfo.dst.height = ALIGN(h, 32);
           mRotInfo.dst.format = MDP_Y_CRCB_H2V2;
        } else
           mRotInfo.dst.format = format;
        mRotInfo.dst_x = 0;
        mRotInfo.dst_y = 0;
        mRotInfo.src_rect.x = 0;
        mRotInfo.src_rect.y = 0;
        mRotInfo.rotations = 0;
        if (requestType == NEW_REQUEST) {
            mRotInfo.enable = 0;
            if(mUIChannel)
                mRotInfo.enable = 1;
            mRotInfo.session_id = 0;
        }
        int result = ioctl(mRotFD, MSM_ROTATOR_IOCTL_START, &mRotInfo);
        if (result) {
            reportError("Rotator session failed");
            ret = false;
        }
    }

    if (ret && ioctl(mFD, MSMFB_OVERLAY_SET, &mOVInfo)) {
        reportError("startOVRotatorSessions, Overlay set failed");
        dump(mOVInfo);
        ret = false;
    }

    if (!ret)
        closeControlChannel();

    return ret;
}

bool OverlayControlChannel::updateOverlaySource(int w, int h, int format,
                        int orientation, bool waitVsync, int requestType) {
    int hw_format = get_mdp_format(format);

    if (UPDATE_RECONFIG_REQUEST == requestType) {
        return setupOverlayRotatorForReconfig(w, h, hw_format, orientation);
    }

    int flags = mOVInfo.flags;
    if (!waitVsync)
        flags |= MDP_OV_PLAY_NOWAIT;
    else
        flags &= ~MDP_OV_PLAY_NOWAIT;
    if (!setOverlayInformation(w, h, hw_format, flags, 0, UPDATE_REQUEST))
        return false;

    return startOVRotatorSessions(w, h, hw_format, UPDATE_REQUEST);
}

bool OverlayControlChannel::startControlChannel(int w, int h,
                                           int format, int fbnum, bool norot,
                                           bool uichannel,
                                           unsigned int format3D, int zorder,
                                           bool waitVsync) {
    mNoRot = norot;
    mFormat = format;
    mUIChannel = uichannel;
    fb_fix_screeninfo finfo;
    fb_var_screeninfo vinfo;
    int hw_format;
    int flags = 0;
    int colorFormat = format;
    if (format & INTERLACE_MASK) {
        flags |= MDP_DEINTERLACE;

        // Get the actual format
        colorFormat = format ^ HAL_PIXEL_FORMAT_INTERLACE;
    }
    hw_format = get_mdp_format(colorFormat);
    if (hw_format < 0) {
        LOGE("Unsupported format: 0x%x", hw_format);
        return false;
    }

    mFormat3D = format3D;

    // Set the share bit for sharing the VG pipe
    flags |= MDP_OV_PIPE_SHARE;

    // Set the nowait flag
    if (!waitVsync)
        flags |= MDP_OV_PLAY_NOWAIT;

    if (!openDevices(fbnum))
        return false;

    //get Z order
    if (!mFormat3D)
        zorder = ZOrderManager::getInstance()->getZ();
    if (zorder == NO_PIPE)
        return false;

    // Check if rotator is enabled
    bool ret = setOverlayInformation(w, h, hw_format, flags, zorder, NEW_REQUEST);
    if (ret)
        ret = startOVRotatorSessions(w, h, hw_format, NEW_REQUEST);
    if (!ret) {
        if (!mFormat3D)
            ZOrderManager::getInstance()->decZ(zorder);
            dump(mOVInfo);
        return false;
    }
    return true;
}

bool OverlayControlChannel::closeControlChannel() {
    if (!isChannelUP())
        return true;

    if (!mNoRot && mRotFD > 0) {
        ioctl(mRotFD, MSM_ROTATOR_IOCTL_FINISH, &(mRotInfo.session_id));
        close(mRotFD);
        mRotFD = -1;
    }

    int ovid = mOVInfo.id;
    ioctl(mFD, MSMFB_OVERLAY_UNSET, &ovid);
    if (m3DOVInfo.is_3d) {
        m3DOVInfo.is_3d = 0;
        ioctl(mFD, MSMFB_OVERLAY_3D, &m3DOVInfo);
    }

    close(mFD);

    if(NO_PIPE != mOVInfo.z_order){
        ZOrderManager::getInstance()->decZ(mOVInfo.z_order);
    }
    memset(&mOVInfo, 0, sizeof(mOVInfo));
    memset(&mRotInfo, 0, sizeof(mRotInfo));
    memset(&m3DOVInfo, 0, sizeof(m3DOVInfo));

    mOVInfo.z_order = NO_PIPE;
    mFD = -1;

    return true;
}

bool OverlayControlChannel::setSource(uint32_t w, uint32_t h,
                        int cFormat, int orientation, bool waitVsync) {
    int format = cFormat & INTERLACE_MASK ?
                (cFormat ^ HAL_PIXEL_FORMAT_INTERLACE) : cFormat;
    format = get_mdp_format(format);
    int width = w;
    int height = h;
    int frmt = format;
    if (mOrientation) {
        width = mRotInfo.src.width;
        height = mRotInfo.src.height;
        frmt = mRotInfo.src.format;
    }
    if (w == width && h == height && format == frmt) {
        int flags = mOVInfo.flags;

        if (!waitVsync)
            mOVInfo.flags |= MDP_OV_PLAY_NOWAIT;
        else
            mOVInfo.flags &= ~MDP_OV_PLAY_NOWAIT;

        if (flags != mOVInfo.flags) {
            if (ioctl(mFD, MSMFB_OVERLAY_SET, &mOVInfo)){
                dump(mOVInfo);
                return false;
            }
        }
        return true;
    }
    return false;
}

bool OverlayControlChannel::setPosition(int x, int y, uint32_t w, uint32_t h) {

    int width = w, height = h;
    if (!isChannelUP() ||
           (x < 0) || (y < 0) || ((x + w) > mFBWidth) ||
           ((y + h) > mFBHeight)) {
        LOGE("setPosition failed: x %d y %d (x+w) %d (y+h) %d FB w %d h %d",
                                x, y, x+w, y+h, mFBWidth,mFBHeight);
        return false;
    }

    mdp_overlay ov;
    ov.id = mOVInfo.id;
    if (ioctl(mFD, MSMFB_OVERLAY_GET, &ov)) {
        reportError("setPosition, overlay GET failed");
        return false;
    }

    /* Scaling of upto a max of 8 times supported */
    if(w >(ov.src_rect.w * HW_OVERLAY_MAGNIFICATION_LIMIT)){
        w = HW_OVERLAY_MAGNIFICATION_LIMIT * ov.src_rect.w;
        x = (mFBWidth - w) / 2;
    }
    if(h >(ov.src_rect.h * HW_OVERLAY_MAGNIFICATION_LIMIT)) {
        h = HW_OVERLAY_MAGNIFICATION_LIMIT * ov.src_rect.h;
        y = (mFBHeight - h) / 2;
   }

    //Use even values for destination co-ordinates, because
    //in case of some videos on rotation, the hardware
    //picks up a line from the padding in source, if odd
    //value are used.
    EVEN_OUT(x);
    EVEN_OUT(y);
    EVEN_OUT(w);
    EVEN_OUT(h);

    ov.dst_rect.x = x;
    ov.dst_rect.y = y;
    ov.dst_rect.w = w;
    ov.dst_rect.h = h;

    if (ioctl(mFD, MSMFB_OVERLAY_SET, &ov)) {
        reportError("setPosition, Overlay SET failed");
        dump(ov);
        return false;
    }
    mOVInfo = ov;

    return true;
}

void OverlayControlChannel::swapOVRotWidthHeight() {
    int tmp = mOVInfo.src.width;
    mOVInfo.src.width = mOVInfo.src.height;
    mOVInfo.src.height = tmp;

    tmp = mOVInfo.src_rect.h;
    mOVInfo.src_rect.h = mOVInfo.src_rect.w;
    mOVInfo.src_rect.w = tmp;

    tmp = mRotInfo.dst.width;
    mRotInfo.dst.width = mRotInfo.dst.height;
    mRotInfo.dst.height = tmp;
}

bool OverlayControlChannel::useVirtualFB() {
    if(!m3DOVInfo.is_3d) {
        m3DOVInfo.is_3d = 1;
        mFBWidth *= 2;
        mFBHeight /= 2;
        m3DOVInfo.width = mFBWidth;
        m3DOVInfo.height = mFBHeight;
        return ioctl(mFD, MSMFB_OVERLAY_3D, &m3DOVInfo) ? false : true;
    }
    return true;
}

bool OverlayControlChannel::setParameter(int param, int value, bool fetch) {
    if (!isChannelUP())
        return false;

    if(param == OVERLAY_TRANSFORM && (value == mOVInfo.user_data[0]))
        return true;

    mdp_overlay ov = mOVInfo;
    if (fetch && ioctl(mFD, MSMFB_OVERLAY_GET, &ov)) {
        reportError("setParameter, overlay GET failed");
        return false;
    }
    mOVInfo = ov;

    switch (param) {
    case OVERLAY_DITHER:
        break;
    case OVERLAY_TRANSFORM:
    {
        int val = mOVInfo.user_data[0];
        if (mNoRot)
            return true;

        int rot = value;
        int flip = 0;

        switch(rot) {
        case 0:
        case HAL_TRANSFORM_FLIP_H:
        case HAL_TRANSFORM_FLIP_V:
        {
            if (val == MDP_ROT_90) {
                    int tmp = mOVInfo.src_rect.y;
                    mOVInfo.src_rect.y = mOVInfo.src.width -
                            (mOVInfo.src_rect.x + mOVInfo.src_rect.w);
                    mOVInfo.src_rect.x = tmp;
                    swapOVRotWidthHeight();
            }
            else if (val == MDP_ROT_270) {
                    int tmp = mOVInfo.src_rect.x;
                    mOVInfo.src_rect.x = mOVInfo.src.height - (
                            mOVInfo.src_rect.y + mOVInfo.src_rect.h);
                    mOVInfo.src_rect.y = tmp;
                    swapOVRotWidthHeight();
            }
            rot = 0;
            flip = value & (HAL_TRANSFORM_FLIP_H|HAL_TRANSFORM_FLIP_V);
            break;
        }
        case HAL_TRANSFORM_ROT_90:
        case (HAL_TRANSFORM_ROT_90|HAL_TRANSFORM_FLIP_H):
        case (HAL_TRANSFORM_ROT_90|HAL_TRANSFORM_FLIP_V):
        {
            if (val == MDP_ROT_270) {
                    mOVInfo.src_rect.x = mOVInfo.src.width - (
                            mOVInfo.src_rect.x + mOVInfo.src_rect.w);
                    mOVInfo.src_rect.y = mOVInfo.src.height - (
                    mOVInfo.src_rect.y + mOVInfo.src_rect.h);
            }
            else if (val == MDP_ROT_NOP || val == MDP_ROT_180) {
                    int tmp = mOVInfo.src_rect.x;
                    mOVInfo.src_rect.x = mOVInfo.src.height -
                               (mOVInfo.src_rect.y + mOVInfo.src_rect.h);
                    mOVInfo.src_rect.y = tmp;
                    swapOVRotWidthHeight();
            }
            rot = HAL_TRANSFORM_ROT_90;
            flip = value & (HAL_TRANSFORM_FLIP_H|HAL_TRANSFORM_FLIP_V);
            break;
        }
        case HAL_TRANSFORM_ROT_180:
        {
            if (val == MDP_ROT_270) {
                    int tmp = mOVInfo.src_rect.y;
                    mOVInfo.src_rect.y = mOVInfo.src.width -
                               (mOVInfo.src_rect.x + mOVInfo.src_rect.w);
                    mOVInfo.src_rect.x = tmp;
                    swapOVRotWidthHeight();
            }
            else if (val == MDP_ROT_90) {
                    int tmp = mOVInfo.src_rect.x;
                    mOVInfo.src_rect.x = mOVInfo.src.height - (
                             mOVInfo.src_rect.y + mOVInfo.src_rect.h);
                    mOVInfo.src_rect.y = tmp;
                    swapOVRotWidthHeight();
            }
            break;
        }
        case HAL_TRANSFORM_ROT_270:
        {
            if (val == MDP_ROT_90) {
                    mOVInfo.src_rect.y = mOVInfo.src.height -
                               (mOVInfo.src_rect.y + mOVInfo.src_rect.h);
                    mOVInfo.src_rect.x = mOVInfo.src.width -
                               (mOVInfo.src_rect.x + mOVInfo.src_rect.w);
            }
            else if (val == MDP_ROT_NOP || val == MDP_ROT_180) {
                    int tmp = mOVInfo.src_rect.y;
                    mOVInfo.src_rect.y = mOVInfo.src.width - (
                        mOVInfo.src_rect.x + mOVInfo.src_rect.w);
                    mOVInfo.src_rect.x = tmp;
                    swapOVRotWidthHeight();
            }
            break;
        }
        default: return false;
    }
    int mdp_rotation = get_mdp_orientation(rot, flip);
    if (mdp_rotation == -1)
        return false;

    mOVInfo.user_data[0] = mdp_rotation;
    mRotInfo.rotations = mOVInfo.user_data[0];

    /* Rotator always outputs non-tiled formats.
    If rotator is used, set Overlay input to non-tiled
    Else, overlay input remains tiled */

    if (mOVInfo.user_data[0]) {
        if (mRotInfo.src.format == MDP_Y_CRCB_H2V2_TILE)
            mOVInfo.src.format = MDP_Y_CRCB_H2V2;
        mRotInfo.enable = 1;
    }
    else {
        if(mRotInfo.src.format == MDP_Y_CRCB_H2V2_TILE)
            mOVInfo.src.format = MDP_Y_CRCB_H2V2_TILE;
        mRotInfo.enable = 0;
        if(mUIChannel)
            mRotInfo.enable = 1;
    }
    if (ioctl(mRotFD, MSM_ROTATOR_IOCTL_START, &mRotInfo)) {
        reportError("setParameter, rotator start failed");
        dump(mRotInfo);
        return false;
    }

    if ((mOVInfo.user_data[0] == MDP_ROT_90) ||
        (mOVInfo.user_data[0] == MDP_ROT_270))
        mOVInfo.flags |= MDP_SOURCE_ROTATED_90;
    else
        mOVInfo.flags &= ~MDP_SOURCE_ROTATED_90;

    if (ioctl(mFD, MSMFB_OVERLAY_SET, &mOVInfo)) {
        reportError("setParameter, overlay set failed");
        dump(mOVInfo);
        return false;
    }
        break;
    }
    default:
        LOGE("Unsupproted param: %d", param);
    return false;
    }
    mOrientation = value;
    return true;
}

bool OverlayControlChannel::setVisualParam(int8_t paramType, float paramValue) {
    if (!isChannelUP()) {
        LOGE("%s: Channel not set", __FUNCTION__);
        return false;
    }

    bool setFlag = false;

    //Sharpness values range from -128 to 127
    //HSIC values range from -100 to 100
    //Integer values must be converted accordingly
    int8_t value;
    if (paramType == SET_SHARPNESS) {
        if (paramValue < 1.0f)
            value = paramValue * NUM_SHARPNESS_VALS
                         - (NUM_SHARPNESS_VALS / 2);
        else
            value = NUM_SHARPNESS_VALS / 2 - 1;
    }
    else {
        value = paramValue * NUM_HSIC_VALS
                         - (NUM_HSIC_VALS / 2);
    }

    mdp_overlay overlay;
    overlay.id = mOVInfo.id;
    if(ioctl(mFD, MSMFB_OVERLAY_GET, &overlay)) {
        reportError("setVisualParam, overlay GET failed");
        return false;
    }
    switch(paramType) {
        case SET_NONE:
            return true;
        case SET_BRIGHTNESS:
            if (overlay.dpp.hsic_params[HSIC_INT] != value) {
                mOVInfo.flags |= MDP_DPP_HSIC;
                mOVInfo.dpp.hsic_params[HSIC_INT] = value;
                setFlag = true;
            }
            break;
        case SET_SHARPNESS:
            if (overlay.dpp.sharp_strength != value) {
                mOVInfo.flags |= MDP_SHARPENING;
                mOVInfo.dpp.sharp_strength = value;
                setFlag = true;
            }
            break;
        case SET_CONTRAST:
            if (overlay.dpp.hsic_params[HSIC_CON] != value) {
                mOVInfo.flags |= MDP_DPP_HSIC;
                mOVInfo.dpp.hsic_params[HSIC_CON] = value;
                setFlag = true;
            }
            break;
        case SET_HUE:
            if (overlay.dpp.hsic_params[HSIC_HUE] != value) {
                mOVInfo.flags |= MDP_DPP_HSIC;
                mOVInfo.dpp.hsic_params[HSIC_HUE] = value;
                setFlag = true;
            }
            break;
        case SET_SATURATION:
            if (overlay.dpp.hsic_params[HSIC_SAT] != value) {
                mOVInfo.flags |= MDP_DPP_HSIC;
                mOVInfo.dpp.hsic_params[HSIC_SAT] = value;
                setFlag = true;
            }
            break;
        case RESET_ALL:
            //set all visual params to a default value
            //passed in from the app
            mOVInfo.flags |= MDP_SHARPENING;
            mOVInfo.flags |= MDP_DPP_HSIC;
            mOVInfo.dpp.sharp_strength = paramValue;
            mOVInfo.dpp.hsic_params[HSIC_HUE] = value;
            mOVInfo.dpp.hsic_params[HSIC_SAT] = value;
            mOVInfo.dpp.hsic_params[HSIC_INT] = value;
            mOVInfo.dpp.hsic_params[HSIC_CON] = value;
            setFlag = true;
            break;
        default:
            return false;
    }
    if (setFlag) {
        if (ioctl(mFD, MSMFB_OVERLAY_SET, &mOVInfo)) {
            reportError("setVisualParam, overlay set failed");
            dump(mOVInfo);
            return false;
        }
    }
    return true;
}

bool OverlayControlChannel::getPosition(int& x, int& y,
                                  uint32_t& w, uint32_t& h) {
    if (!isChannelUP())
        return false;
    //mOVInfo has the current Overlay Position
    x = mOVInfo.dst_rect.x;
    y = mOVInfo.dst_rect.y;
    w = mOVInfo.dst_rect.w;
    h = mOVInfo.dst_rect.h;

    return true;
}

bool OverlayControlChannel::getOrientation(int& orientation) const {
    if (!isChannelUP())
        return false;
    // mOVInfo has the current orientation
    orientation = mOVInfo.user_data[0];
    return true;
}
bool OverlayControlChannel::getOvSessionID(int& sessionID) const {
    if (!isChannelUP())
        return false;
    sessionID = mOVInfo.id;
    return true;
}

bool OverlayControlChannel::getRotSessionID(int& sessionID) const {
    if (!isChannelUP())
        return false;
    sessionID = mRotInfo.session_id;
    return true;
}

bool OverlayControlChannel::getSize(int& size) const {
    if (!isChannelUP())
        return false;
    size = mSize;
    return true;
}

OverlayDataChannel::OverlayDataChannel() : mNoRot(false), mFD(-1), mRotFD(-1),
                                  mPmemFD(-1), mPmemAddr(0), mUpdateDataChannel(0) {
#ifdef USE_ION
    mAlloc = gralloc::IAllocController::getInstance();
#endif
}

OverlayDataChannel::~OverlayDataChannel() {
    closeDataChannel();
}

bool OverlayDataChannel::startDataChannel(
               const OverlayControlChannel& objOvCtrlChannel,
               int fbnum, bool norot, bool uichannel, int num_buffers) {
    int ovid, rotid, size;
    mNoRot = norot;
    memset(&mOvData, 0, sizeof(mOvData));
    memset(&mOvDataRot, 0, sizeof(mOvDataRot));
    memset(&mRotData, 0, sizeof(mRotData));
    if (objOvCtrlChannel.getOvSessionID(ovid) &&
            objOvCtrlChannel.getRotSessionID(rotid) &&
            objOvCtrlChannel.getSize(size)) {
        return startDataChannel(ovid, rotid, size, fbnum,
                      norot, uichannel, num_buffers);
    }
    else
        return false;
}

bool OverlayDataChannel::openDevices(int fbnum, bool uichannel, int num_buffers) {
    if (fbnum < 0)
        return false;
    char const * const device_template =
                      "/dev/graphics/fb%u";
    char dev_name[64];
    snprintf(dev_name, 64, device_template, fbnum);

    mFD = open(dev_name, O_RDWR, 0);
    if (mFD < 0) {
        reportError("Cant open framebuffer ");
        return false;
    }
    if (!mNoRot) {
        mRotFD = open("/dev/msm_rotator", O_RDWR, 0);
        if (mRotFD < 0) {
            reportError("Cant open rotator device");
            close(mFD);
            mFD = -1;
            return false;
        }

        return mapRotatorMemory(num_buffers, uichannel, NEW_REQUEST);
    }
    return true;
}

bool OverlayDataChannel::mapRotatorMemory(int num_buffers, bool uiChannel, int requestType)
{
    mPmemAddr = MAP_FAILED;

#ifdef USE_ION
    alloc_data data;
    data.base = 0;
    data.fd = -1;
    data.offset = 0;
    data.size = mPmemOffset * num_buffers;
    data.align = getpagesize();
    data.uncached = true;

    int err = mAlloc->allocate(data, GRALLOC_USAGE_PRIVATE_ADSP_HEAP, 0);
    if(err) {
         reportError("Cant allocate from ION");
         close(mFD);
         mFD = -1;
         close(mRotFD);
         mRotFD = -1;
         return false;
    }
    mPmemFD = data.fd;
    mPmemAddr = data.base;
    mBufferType = data.bufferType;
#else
    if(!uiChannel) {
        mPmemFD = open("/dev/pmem_smipool", O_RDWR | O_SYNC);
        if(mPmemFD >= 0)
            mPmemAddr = (void *) mmap(NULL, mPmemOffset * num_buffers, PROT_READ | PROT_WRITE,
                                      MAP_SHARED, mPmemFD, 0);
    }

    if (mPmemAddr == MAP_FAILED) {
        mPmemFD = open("/dev/pmem_adsp", O_RDWR | O_SYNC);
        if (mPmemFD < 0) {
            reportError("Cant open pmem_adsp ");
            close(mFD);
            mFD = -1;
            close(mRotFD);
            mRotFD = -1;
            return false;
        } else {
            mPmemAddr = (void *) mmap(NULL, mPmemOffset * num_buffers, PROT_READ | PROT_WRITE,
                                      MAP_SHARED, mPmemFD, 0);
            if (mPmemAddr == MAP_FAILED) {
                reportError("Cant map pmem_adsp ");
                close(mFD);
                mFD = -1;
                close(mPmemFD);
                mPmemFD = -1;
                close(mRotFD);
                mRotFD = -1;
                return false;
            }
        }
    }
#endif
    // Set this flag if source memory is fb
    if(uiChannel)
        mRotData.src.flags |= MDP_MEMORY_ID_TYPE_FB;

    mOvDataRot.data.memory_id = mPmemFD;
    mRotData.dst.memory_id = mPmemFD;
    mRotData.dst.offset = 0;

    mNumBuffers = num_buffers;
    mCurrentItem = 0;
    for (int i = 0; i < num_buffers; i++)
        mRotOffset[i] = i * mPmemOffset;

    return true;
}

bool OverlayDataChannel::updateDataChannel(int updateStatus, int size) {
    mUpdateDataChannel = updateStatus;
    mNewPmemOffset = size;
    return true;
}

bool OverlayDataChannel::startDataChannel(int ovid, int rotid, int size,
                                   int fbnum, bool norot,
                                   bool uichannel, int num_buffers) {
    memset(&mOvData, 0, sizeof(mOvData));
    memset(&mOvDataRot, 0, sizeof(mOvDataRot));
    memset(&mRotData, 0, sizeof(mRotData));
    mNoRot = norot;
    mOvData.data.memory_id = -1;
    mOvData.id = ovid;
    mOvDataRot = mOvData;
    mPmemOffset = size;
    mRotData.session_id = rotid;
    mNumBuffers = 0;
    mCurrentItem = 0;
    mUpdateDataChannel = 0;

    return openDevices(fbnum, uichannel, num_buffers);
}

bool OverlayDataChannel::closeDataChannel() {
    if (!isChannelUP())
        return true;

    if (!mNoRot && mRotFD > 0) {
#ifdef USE_ION
        sp<IMemAlloc> memalloc = mAlloc->getAllocator(mBufferType);
        memalloc->free_buffer(mPmemAddr, mPmemOffset * mNumBuffers, 0, mPmemFD);
#else
        munmap(mPmemAddr, mPmemOffset * mNumBuffers);
        close(mPmemFD);
#endif
        mPmemFD = -1;
        close(mRotFD);
        mRotFD = -1;
    }
    close(mFD);
    mFD = -1;
    memset(&mOvData, 0, sizeof(mOvData));
    memset(&mOvDataRot, 0, sizeof(mOvDataRot));
    memset(&mRotData, 0, sizeof(mRotData));

    mNumBuffers = 0;
    mCurrentItem = 0;
    mUpdateDataChannel = 0;

    return true;
}

bool OverlayDataChannel::setFd(int fd) {
    mOvData.data.memory_id = fd;
    return true;
}

bool OverlayDataChannel::queueBuffer(uint32_t offset) {
    if ((!isChannelUP()) || mOvData.data.memory_id < 0) {
        LOGE("QueueBuffer failed, isChannelUp %s, file descriptor %d",
                isChannelUP() ? "true" : "false", mOvData.data.memory_id);
        return false;
    }

    int oldPmemFD = -1;
    void* oldPmemAddr = MAP_FAILED;
    uint32_t oldPmemOffset = -1;
    bool result;
    if (!mNoRot) {
        if (mUpdateDataChannel) {
            oldPmemFD = mPmemFD;
            oldPmemAddr = mPmemAddr;
            oldPmemOffset = mPmemOffset;
            mPmemOffset = mNewPmemOffset;
            mNewPmemOffset = -1;
            // Map the new PMEM memory
            result = mapRotatorMemory(mNumBuffers, 0, UPDATE_REQUEST);
            if (!result) {
                LOGE("queueBuffer: mapRotatorMemory failed");
                return false;
            }
        }
    }

    result = queue(offset);

    // Unmap the old PMEM memory after the queueBuffer has returned
    if (oldPmemFD != -1 && oldPmemAddr != MAP_FAILED) {
#ifdef USE_ION
        sp<IMemAlloc> memalloc = mAlloc->getAllocator(mBufferType);
        memalloc->free_buffer(oldPmemAddr, oldPmemOffset * mNumBuffers, 0, oldPmemFD);
#else
        munmap(oldPmemAddr, oldPmemOffset * mNumBuffers);
        close(oldPmemFD);
#endif
        oldPmemFD = -1;
    }
    return result;
}

bool OverlayDataChannel::queue(uint32_t offset) {
    msmfb_overlay_data *odPtr;
    mOvData.data.offset = offset;
    odPtr = &mOvData;

    if (!mNoRot) {
        mRotData.src.memory_id = mOvData.data.memory_id;
        mRotData.src.offset = offset;
        mRotData.dst.offset = (mRotData.dst.offset) ? 0 : mPmemOffset;
        mRotData.dst.offset = mRotOffset[mCurrentItem];
        mCurrentItem = (mCurrentItem + 1) % mNumBuffers;

        int result = ioctl(mRotFD,
                               MSM_ROTATOR_IOCTL_ROTATE, &mRotData);

        if (!result) {
            mOvDataRot.data.offset = (uint32_t) mRotData.dst.offset;
            odPtr = &mOvDataRot;
        }
    }

    if (ioctl(mFD, MSMFB_OVERLAY_PLAY, odPtr)) {
        reportError("overlay play failed.");
        return false;
    }

    return true;
}

bool OverlayDataChannel::waitForHdmiVsync() {
    if (!isChannelUP()) {
        reportError("waitForHdmiVsync: channel not up");
        return false;
    }
    if (ioctl(mFD, MSMFB_OVERLAY_PLAY_WAIT, &mOvData)) {
        reportError("waitForHdmiVsync: MSMFB_OVERLAY_PLAY_WAIT failed");
        return false;
    }
    return true;
}

bool OverlayDataChannel::getCropS3D(overlay_rect *inRect, int channel, int format,
                                    overlay_rect *rect) {
    // for the 3D usecase extract channels from a frame
    switch (format & INPUT_MASK_3D) {
    case HAL_3D_IN_SIDE_BY_SIDE_L_R:
        if(channel == 0) {
            rect->x = 0;
            rect->y = 0;
            rect->w = inRect->w/2;
            rect->h = inRect->h;
        } else {
            rect->x = inRect->w/2;
            rect->y = 0;
            rect->w = inRect->w/2;
            rect->h = inRect->h;
        }
        break;
    case HAL_3D_IN_SIDE_BY_SIDE_R_L:
         if(channel == 1) {
            rect->x = 0;
            rect->y = 0;
            rect->w = inRect->w/2;
            rect->h = inRect->h;
        } else {
            rect->x = inRect->w/2;
            rect->y = 0;
            rect->w = inRect->w/2;
            rect->h = inRect->h;
        }
         break;
    case HAL_3D_IN_TOP_BOTTOM:
        if(channel == 0) {
            rect->x = 0;
            rect->y = 0;
            rect->w = inRect->w;
            rect->h = inRect->h/2;
        } else {
            rect->x = 0;
            rect->y = inRect->h/2;
            rect->w = inRect->w;
            rect->h = inRect->h/2;
        }
        break;
    case HAL_3D_IN_INTERLEAVE:
      break;
    default:
        LOGE("Unsupported 3D format: 0x%x",format);
        break;
   }
   return true;
}

bool OverlayDataChannel::setCrop(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (!isChannelUP()) {
        LOGE("%s: Channel not set", __FUNCTION__);
        return false;
    }

    mdp_overlay ov;
    ov.id = mOvData.id;
    if (ioctl(mFD, MSMFB_OVERLAY_GET, &ov)) {
        reportError("setCrop, overlay GET failed");
        return false;
    }

    if ((ov.user_data[0] == MDP_ROT_90) ||
        (ov.user_data[0] == (MDP_ROT_90 | MDP_FLIP_UD)) ||
        (ov.user_data[0] == (MDP_ROT_90 | MDP_FLIP_LR))){
        if (ov.src.width < (y + h))
            return false;

        uint32_t tmp = x;
        x = ov.src.width - (y + h);
        y = tmp;

        tmp = w;
        w = h;
        h = tmp;
    }
    else if (ov.user_data[0] == MDP_ROT_270) {
        if (ov.src.height < (x + w))
            return false;

        uint32_t tmp = y;
        y = ov.src.height - (x + w);
        x = tmp;

        tmp = w;
        w = h;
        h = tmp;
    }
    else if(ov.user_data[0] == MDP_ROT_180) {
        if ((ov.src.height < (y + h)) || (ov.src.width < ( x + w)))
           return false;

        x = ov.src.width - (x + w);
        y = ov.src.height - (y + h);
    }


    if ((ov.src_rect.x == x) &&
           (ov.src_rect.y == y) &&
           (ov.src_rect.w == w) &&
           (ov.src_rect.h == h))
        return true;

    normalize_crop(x, w);
    normalize_crop(y, h);

    ov.src_rect.x = x;
    ov.src_rect.y = y;
    ov.src_rect.w = w;
    ov.src_rect.h = h;

    /* Scaling of upto a max of 8 times supported */
    if(ov.dst_rect.w >(ov.src_rect.w * HW_OVERLAY_MAGNIFICATION_LIMIT)){
        ov.dst_rect.w = HW_OVERLAY_MAGNIFICATION_LIMIT * ov.src_rect.w;
    }
    if(ov.dst_rect.h >(ov.src_rect.h * HW_OVERLAY_MAGNIFICATION_LIMIT)) {
        ov.dst_rect.h = HW_OVERLAY_MAGNIFICATION_LIMIT * ov.src_rect.h;
    }
    if (ioctl(mFD, MSMFB_OVERLAY_SET, &ov)) {
        reportError("setCrop, overlay set error");
        return false;
    }

    return true;
}

/**************** Class Reconfig *************************************/
Reconfiguration::Reconfiguration()
{
    LOGD("%s", __func__);
    init();
}

void Reconfiguration::init()
{
   mReconfigurationStateChanged = false;
    mReconfigStatus = RECONFIG_OFF;
}

void Reconfiguration::closeRotator() {
    if (mRotator.isSessionInUse()) {
        mRotator.closeRotSession();
    }
}

Reconfiguration::~Reconfiguration()
{
    mReconfigStatus = RECONFIG_OFF;
    closeRotator();
}

int get_rotator_info(int w, int h, int format, msm_rotator_img_info *rotInfo)
{
    format = get_mdp_format(format);

    rotInfo->src.format = format;
    rotInfo->src.width = w;
    rotInfo->src.height = h;
    rotInfo->src_rect.w = w;
    rotInfo->src_rect.h = h;
    rotInfo->dst.width = w;
    rotInfo->dst.height = h;
    if(format == MDP_Y_CRCB_H2V2_TILE) {
        rotInfo->src.width =  ALIGN(w, 64);
        rotInfo->src.height = ALIGN(h, 32);
        rotInfo->src_rect.w = ALIGN(w, 64);
        rotInfo->src_rect.h = ALIGN(h, 32);
        rotInfo->dst.width =  ALIGN(w, 64);
        rotInfo->dst.height = ALIGN(h, 32);
        rotInfo->dst.format = MDP_Y_CRCB_H2V2;
    } else {
        rotInfo->dst.format = format;
    }
    rotInfo->dst_x = 0;
    rotInfo->dst_y = 0;
    rotInfo->src_rect.x = 0;
    rotInfo->src_rect.y = 0;
    rotInfo->rotations = 0;
    rotInfo->session_id = 0;
    rotInfo->enable = 1;
    return 0;
}

int Reconfiguration::setupReconfigBuffer(const eReconfigStatus reconfigStatus,
                                         int w, int h, int format,
                                         const overlay_play_info& playInfo)
{
    int ret = 0;
    format = COLOR_FORMAT(format);
    int size = get_size(get_mdp_format(format), w, h);
    LOGD("setupReconfigBuffer E");

    updateStatusChangeEvent(reconfigStatus);

    switch (reconfigStatus) {
    case RECONFIG_ON: {
        // Start the rotator if not started
        msm_rotator_img_info rotInfo;
        mReconfigStatus = reconfigStatus;
        if (!getIsStatusChanged() &&
            mBufferInfo.width == w &&
            mBufferInfo.height == h &&
            mBufferInfo.format == format) {
            return 0;
        }
        get_rotator_info (w, h, format, &rotInfo);
        if (!mRotator.isSessionInUse())
            ret = mRotator.startRotSession(rotInfo, 1);
        else
            ret = mRotator.updateRotSession(rotInfo, size);
        if (ret) {
            LOGE("%s: startRotSession failed", __func__);
            return -1;
        }

        // Rotate
        msm_rotator_data_info rotData;
        memset(&rotData, 0, sizeof(rotData));
        rotData.src.memory_id = playInfo.fd;
        rotData.src.offset = playInfo.offset;
        LOGD("call rotate: input: fd = %d offset= 0x%x", rotData.src.memory_id, rotData.src.offset);
        ret = mRotator.rotateBuffer(rotData);
        if (ret) {
            LOGE("Reconfiguration::setupReconfigBuffer rotateBuffer failed");
            return -1;
        }

        // Store destination params
        mPlayInfo.fd = rotData.dst.memory_id;
        mPlayInfo.offset = rotData.dst.offset;
        mBufferInfo.width = w;
        mBufferInfo.height = h;
        mBufferInfo.format = format;
    } break;
    case RECONFIG_OFF: {
        mReconfigStatus = reconfigStatus;
    } break;
    default: {
      LOGE("%s: invalid case reconfigStatus = %d", __func__, reconfigStatus);
    }
    }

    LOGD("setupReconfigBuffer X");
    return ret;
}

int Reconfiguration::getReconfigBuffer(overlay_play_info *info)
{
    int ret = 0;
    if (!info) {
        LOGE("Reconfiguration::getReconfigBuffer invalid parameter");
        return -1;
    }

    switch(mReconfigStatus) {
        case RECONFIG_OFF: {
            info->fd = -1;
            info->offset = 0;
            ret = -1;
        } break;
        case RECONFIG_ON: {
            info->fd = mPlayInfo.fd;
            info->offset = mPlayInfo.offset;
        } break;
        default: {
            LOGE("%s: invalid case mReconfigStatus = %d", __func__, mReconfigStatus);
        } break;
    }

    return ret;
}

void Reconfiguration::resetReconfigurationStatus()
{
    updateStatusChangeEvent(RECONFIG_OFF);
    mReconfigStatus = RECONFIG_OFF;
    mBufferInfo.width = mBufferInfo.height = 0;
    mBufferInfo.format = 0;
}


float ActionSafe::widthRatio = 0.0f;
float ActionSafe::heightRatio = 0.0f;
