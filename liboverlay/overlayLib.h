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

#ifndef INCLUDE_OVERLAY_LIB
#define INCLUDE_OVERLAY_LIB

#include <cutils/log.h>
#include <cutils/properties.h>
#include <cutils/atomic.h>

#include <hardware/hardware.h>
#include <hardware/gralloc.h>

#include <dlfcn.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>

#include <linux/fb.h>
#include <linux/msm_mdp.h>
#include <linux/msm_rotator.h>
#include <linux/android_pmem.h>

#include <sys/mman.h>
#include <sys/ioctl.h>
#include <hardware/overlay.h>

#include <utils/threads.h>
#include <utils/RefBase.h>
#include <alloc_controller.h>
#include <memalloc.h>
#define HW_OVERLAY_MAGNIFICATION_LIMIT 8
#define HW_OVERLAY_MINIFICATION_LIMIT HW_OVERLAY_MAGNIFICATION_LIMIT

#define EVEN_OUT(x) if (x & 0x0001) {x--;}
#define NO_PIPE -1
#define VG0_PIPE 0
#define VG1_PIPE 1
#define NUM_CHANNELS 2
#define NUM_FB_DEVICES 2
#define FRAMEBUFFER_0 0
#define FRAMEBUFFER_1 1
#define NUM_SHARPNESS_VALS 256
#define NUM_HSIC_VALS 200

// Struct to hold the buffer info: geometry and size
struct overlay_buffer_info {
    int width;
    int height;
    int format;
};

enum {
    NEW_REQUEST,
    UPDATE_REQUEST,
    UPDATE_RECONFIG_REQUEST
};

/* ------------------------------- 3D defines ---------------------------------------*/
// The compound format passed to the overlay is
// ABCCC where A is the input 3D format,
// B is the output 3D format
// CCC is the color format e.g YCbCr420SP YCrCb420SP etc.
#define FORMAT_3D(x) (x & 0xFF000)
#define COLOR_FORMAT(x) (x & 0xFFF)
// in the final 3D format, the MSB 2Bytes are the input format and the
// LSB 2bytes are the output format. Shift the output byte 12 bits.
#define SHIFT_OUTPUT_3D 12
#define FORMAT_3D_OUTPUT(x) ((x & 0xF000) >> SHIFT_OUTPUT_3D)
#define FORMAT_3D_INPUT(x)  (x & 0xF0000)
#define INPUT_MASK_3D  0xFFFF0000
#define OUTPUT_MASK_3D 0x0000FFFF
#define SHIFT_3D       16
// The output format is the 2MSB bytes. Shift the format by 12 to reflect this
#define HAL_3D_OUT_SIDE_BY_SIDE_MASK (HAL_3D_OUT_SIDE_BY_SIDE >> SHIFT_OUTPUT_3D)
#define HAL_3D_OUT_TOP_BOTTOM_MASK   (HAL_3D_OUT_TOP_BOTTOM   >> SHIFT_OUTPUT_3D)
#define HAL_3D_OUT_INTERLEAVE_MASK   (HAL_3D_OUT_INTERLEAVE   >> SHIFT_OUTPUT_3D)
#define HAL_3D_OUT_MONOSCOPIC_MASK   (HAL_3D_OUT_MONOSCOPIC   >> SHIFT_OUTPUT_3D)

// 3D panel barrier orientation
#define BARRIER_LANDSCAPE 1
#define BARRIER_PORTRAIT  2

#define FORMAT_3D_FILE        "/sys/class/graphics/fb1/format_3d"
#define EDID_3D_INFO_FILE     "/sys/class/graphics/fb1/3d_present"
#define BARRIER_FILE          "/sys/devices/platform/mipi_novatek.0/enable_3d_barrier"
/* -------------------------- end 3D defines ----------------------------------------*/

struct overlay_play_info {
    int fd;
    int offset;

    overlay_play_info() : fd(-1), offset(0) {}
    overlay_play_info(int fd, int offset) : fd(fd), offset(offset) {}
};

enum eReconfigStatus{
    RECONFIG_ON,
    RECONFIG_OFF
};

typedef struct mdp_rect overlay_rect;

using android::Mutex;
namespace overlay {

    enum {
        OV_UI_MIRROR_TV = 0,
        OV_2D_VIDEO_ON_PANEL,
        OV_2D_VIDEO_ON_TV,
        OV_3D_VIDEO_2D_PANEL,
        OV_3D_VIDEO_2D_TV,
        OV_3D_VIDEO_3D_PANEL,
        OV_3D_VIDEO_3D_TV
    };

    enum status_t {
        NO_ERROR,
        INVALID_OPERATION = -ENOSYS,
        BAD_VALUE = -EINVAL,
        NO_INIT = -ENODEV,
        ALREADY_EXISTS = -EEXIST
    };

    bool isHDMIConnected();
    bool is3DTV();
    bool isPanel3D();
    bool usePanel3D();
    bool send3DInfoPacket(unsigned int format3D);
    bool enableBarrier(unsigned int orientation);
    unsigned int  getOverlayConfig (unsigned int format3D, bool poll = true,
            bool isHDMI = false);
    int initOverlay();
    int get_mdp_format(int format);
    int get_size(int format, int w, int h);
    int get_mdp_orientation(int rotation, int flip);
    void normalize_crop(uint32_t& xy, uint32_t& wh);

    const int max_num_buffers = 3;

    /* Print values being sent to driver in case of ioctl failures
       These logs are enabled only if DEBUG_OVERLAY is true       */
    void dump(msm_rotator_img_info& mRotInfo);
    void dump(mdp_overlay& mOvInfo);
    const char* getFormatString( int format);

    //singleton class to decide the z order of new overlay surfaces
    class ZOrderManager {
        bool mInUse[NUM_CHANNELS];
        static ZOrderManager *mInstance;
        Mutex *mObjMutex;
        ZOrderManager(){
            for (int i = 0;i < NUM_CHANNELS;i++)
                mInUse[i] = false;
            mObjMutex = new Mutex();
        }
        public:
        static ZOrderManager* getInstance(){
            if (!mInstance){
                mInstance = new ZOrderManager;
            }
            return mInstance;
        }
        int getZ();
        void decZ(int channel);
        bool peekZ(int channel) const;
    };

    /*
     * Rotator class, manages rotation of the buffers
     * It communicates with Rotator driver, provides following services
     * Start rotator session
     * Rotate buffer
     */

    class Rotator {
        int mFD;
        int mSessionID;
        int mPmemFD;
        void* mPmemAddr;
        int mRotOffset[max_num_buffers];
        int mCurrentItem;
        int mNumBuffers;
        int mSize;
        android::sp<gralloc::IAllocController> mAlloc;
        int mBufferType;
        Rotator(const Rotator& objROtator);
        Rotator& operator=(const Rotator& objRotator);

        public:
        explicit Rotator() : mFD(NO_INIT), mSessionID(NO_INIT), mPmemFD(-1)
        {
#ifdef USE_ION
            mAlloc = gralloc::IAllocController::getInstance();
#endif
        }
        ~Rotator() { closeRotSession(); }
        status_t startRotSession(msm_rotator_img_info& rotInfo,
                int numBuffers = max_num_buffers);
        status_t updateRotSession(msm_rotator_img_info& rotInfo, int size);
        status_t closeRotSession();
        bool isSessionInUse() { return (mSessionID == NO_INIT) ? false : true; }
        status_t rotateBuffer(msm_rotator_data_info& rotData);
    };

    class Reconfiguration {
        public:
        Reconfiguration();
        ~Reconfiguration();
        void closeRotator();
        int setupReconfigBuffer(const eReconfigStatus reconfigStatus,
                int w, int h, int format,
                const overlay_play_info& playInfo);
        eReconfigStatus getReconfigStatus() const { return mReconfigStatus; }
        int getReconfigBuffer(overlay_play_info *info);
        void resetReconfigurationStatus();
        bool getIsStatusChanged() const { return mReconfigurationStateChanged; }

        private:
        void init();
        void updateStatusChangeEvent(int newStatus) { mReconfigurationStateChanged =
                (newStatus != mReconfigStatus); }
        eReconfigStatus mReconfigStatus;
        overlay_buffer_info mBufferInfo;
        overlay_play_info mPlayInfo;
        Rotator mRotator;
        bool mReconfigurationStateChanged;
    };

    class OverlayControlChannel {

        enum {
            SET_NONE = 0,
            SET_BRIGHTNESS,
            SET_SHARPNESS,
            SET_CONTRAST,
            SET_HUE,
            SET_SATURATION,
            RESET_ALL
        };
        bool mNoRot;

        int mFBWidth;
        int mFBHeight;
        int mFBbpp;
        int mFBystride;
        int mFormat;
        int mFD;
        int mRotFD;
        int mSize;
        int mOrientation;
        unsigned int mFormat3D;
        bool mUIChannel;
        mdp_overlay mOVInfo;
        msm_rotator_img_info mRotInfo;
        msmfb_overlay_3d m3DOVInfo;
        bool openDevices(int fbnum = -1);
        bool setOverlayInformation(int w, int h, int format,
                int flags, int zorder = 0, int requestType = UPDATE_REQUEST);
        bool startOVRotatorSessions(int w, int h, int format,
                int requestType = UPDATE_REQUEST);
        void swapOVRotWidthHeight();
        bool setupOverlayRotatorForReconfig(int w, int h, int format,
                int orientation);

        public:
        OverlayControlChannel();
        ~OverlayControlChannel();
        bool startControlChannel(int w, int h, int format,
                int fbnum, bool norot = false,
                bool uichannel = false,
                unsigned int format3D = 0, int zorder = 0,
                bool waitVsync = false);
        bool closeControlChannel();
        bool setPosition(int x, int y, uint32_t w, uint32_t h);
        bool setParameter(int param, int value, bool fetch = true);
        bool getPosition(int& x, int& y, uint32_t& w, uint32_t& h);
        bool getOvSessionID(int& sessionID) const;
        bool getRotSessionID(int& sessionID) const;
        bool getSize(int& size) const;
        bool isChannelUP() const { return (mFD > 0); }
        int getFBWidth() const { return mFBWidth; }
        int getFBHeight() const { return mFBHeight; }
        int getFormat3D() const { return mFormat3D; }
        bool getOrientation(int& orientation) const;
        bool setSource(uint32_t w, uint32_t h, int format,
                int orientation, bool waitVsync);
        bool getAspectRatioPosition(int w, int h, overlay_rect *rect);
        bool getPositionS3D(int channel, int format, overlay_rect *rect);
        bool updateOverlaySource(int w, int h, int format, int orientation,
                bool waitVsync, int requestType = UPDATE_REQUEST);
        int  getFormat() const { return mFormat; }
        bool setVisualParam(int8_t paramType, float paramValue);
        bool useVirtualFB ();
        int  getFlags() const { return mOVInfo.flags; }
    };

    class OverlayDataChannel {

        bool mNoRot;
        int mFD;
        int mRotFD;
        int mPmemFD;
        void* mPmemAddr;
        uint32_t mPmemOffset;
        uint32_t mNewPmemOffset;
        msmfb_overlay_data mOvData;
        msmfb_overlay_data mOvDataRot;
        msm_rotator_data_info mRotData;
        int mRotOffset[max_num_buffers];
        int mCurrentItem;
        int mNumBuffers;
        int mUpdateDataChannel;
        android::sp<gralloc::IAllocController> mAlloc;
        int mBufferType;

        bool openDevices(int fbnum = -1, bool uichannel = false, int num_buffers = 2);
        bool mapRotatorMemory(int num_buffers, bool uiChannel, int requestType);
        bool queue(uint32_t offset);

        public:
        OverlayDataChannel();
        ~OverlayDataChannel();
        bool startDataChannel(const OverlayControlChannel& objOvCtrlChannel,
                int fbnum, bool norot = false,
                bool uichannel = false, int num_buffers = 2);
        bool startDataChannel(int ovid, int rotid, int size,
                int fbnum, bool norot = false, bool uichannel = false,
                int num_buffers = 2);
        bool closeDataChannel();
        bool setFd(int fd);
        bool queueBuffer(uint32_t offset);
        bool waitForHdmiVsync();
        bool setCrop(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
        bool getCropS3D(overlay_rect *inRect, int channel, int format, overlay_rect *rect);
        bool isChannelUP() const { return (mFD > 0); }
        bool updateDataChannel(int updateStatus, int size);
    };

    /*
     * Overlay class for single thread application
     * A multiple thread/process application need to use Overlay HAL
     */
    class Overlay {

        bool mChannelUP;
        bool mHDMIConnected;
        unsigned int mS3DFormat;
        int mState;
        overlay_buffer_info mOVBufferInfo;
        //Actual source width and height of overlay
        int mSrcWidth;
        int mSrcHeight;
        OverlayControlChannel objOvCtrlChannel[2];
        OverlayDataChannel    objOvDataChannel[2];
        Reconfiguration       mReconfiguration;
        public:
        Overlay();
        ~Overlay();

        bool startChannel(int w, int h, int format, int fbnum, bool norot = false,
                bool uichannel = false, unsigned int format3D = 0,
                int channel = 0, bool waitVsync = false,
                int num_buffers = 2);
        bool closeChannel();
        bool closeHDMIChannel();
        bool setPosition(int x, int y, uint32_t w, uint32_t h);
        bool setParameter(int param, int value);
        bool setOrientation(int value, int channel = 0);
        bool setFd(int fd, int channel = 0);
        bool queueBuffer(uint32_t offset, int channel = 0);
        bool getPosition(int& x, int& y, uint32_t& w, uint32_t& h, int channel = 0);
        bool isChannelUP() const { return mChannelUP; }
        int getFBWidth(int channel = 0) const;
        int getFBHeight(int channel = 0) const;
        bool getOrientation(int& orientation, int channel = 0) const;
        bool queueBuffer(buffer_handle_t buffer);
        bool queueBuffer(buffer_handle_t buffer, int channel);
        bool waitForHdmiVsync(int channel);
        bool setSource(uint32_t w, uint32_t h, int format,
                int orientation, bool hdmiConnected,
                bool waitVsync = false, int numBuffers = 2);
        bool setCrop(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
        void setVisualParam(int8_t paramType, float paramValue);
        bool updateOverlaySource(int w, int h, int format, int orientation,
                bool waitVsync = true, int requestType = UPDATE_REQUEST);
        bool setReconfigurationInfo(eReconfigStatus reconfigStatus, int w,
                int h, int format, const overlay_rect crop,
                const overlay_rect destination,
                const overlay_play_info& playInfo, int orientation);
        void resetReconfigStatus() { mReconfiguration.resetReconfigurationStatus(); }

        private:
        bool setChannelPosition(int x, int y, uint32_t w, uint32_t h, int channel = 0);
        bool setChannelCrop(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int channel);
        bool queueBuffer(int fd, uint32_t offset, int channel);
    };

    struct overlay_shared_data {
        volatile bool isControlSetup;
        unsigned int state;
        int rotid[2];
        int ovid[2];
    };

    /* Holds user set values for width and height adjustments,
     * to avoid overscan effect on HDTV.
     */
    class ActionSafe {
        static float widthRatio;
        static float heightRatio;
        public:
        static float getWidthRatio() { return widthRatio; }
        static float getHeightRatio() { return heightRatio; }
        static void setWidthRatio(float ratio) { widthRatio = ratio; }
        static void setHeightRatio(float ratio) { heightRatio = ratio; }
    };
};
#endif
