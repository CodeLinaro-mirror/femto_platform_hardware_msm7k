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

// TODO
// -- replace Condition::wait with Condition::waitRelative
// -- use read/write locks

//#define LOG_NDEBUG 0
#define LOG_TAG "QualcommCameraHardware"
#include <utils/Log.h>
#include <utils/threads.h>
#include <utils/MemoryHeapPmem.h>
#include <utils/String16.h>
#include <cutils/properties.h>
#include <math.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

#if HAVE_ANDROID_OS
#include <linux/android_pmem.h>
#endif

#include "linux/msm_mdp.h"
#include <linux/fb.h>
#include <linux/ioctl.h>
#include <media/msm_camera.h>
#include <hardware/copybit.h>

#define CAPTURE_RAW 0
#define PRINT_TIME 0

#define PICTURE_WIDTH     1280
#define PICTURE_HEIGHT    960

#define SNAPSHOT_BUFFER_SIZE    (PICTURE_WIDTH * PICTURE_HEIGHT * 3/2)

#define CAMERA_IOCTL_TIMEOUT_MS  5000

extern "C" {

#include <fcntl.h>
#include <time.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <assert.h>
#include <stdlib.h>
#include <ctype.h>
#include <signal.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <stdlib.h>
#include <camera.h>
#include <camframe.h>
#include "cam_mmap.h"
#include "jpeg_encoder.h"

#if DLOPEN_LIBMMCAMERA
#include <dlfcn.h>
#endif
#include <sys/system_properties.h>

#ifdef TRUE
#undef TRUE
#endif

#ifdef FALSE
#undef FALSE
#endif

#define TRUE 1 /* Boolean true value. */
#define FALSE 0 /* Boolean false value. */

#define PREVIEW_FRAMES_NUM  4

typedef struct {
    int width;
    int height;
} preview_size_type;

static preview_size_type preview_sizes[] = {
    { 800, 480 }, //WVGA
    { 640, 480 }, //VGA
    { 480, 320 }, // HVGA
    { 352, 288 }, // CIF
    { 320, 240 }, // QVGA
    { 176, 144 }, // QCIF
};

#define PREVIEW_SIZE_COUNT (sizeof(preview_sizes)/sizeof(preview_size_type))
#define DEFAULT_PREVIEW_SETTING 4

#ifdef Q12
#undef Q12
#endif

#define Q12 4096

typedef struct {
    uint32_t aspect_ratio;
    uint32_t width;
    uint32_t height;
} thumbnail_size_type;

static thumbnail_size_type thumbnail_sizes[] = {
    { 7281, 256, 144 }, //1.777778
    { 6826, 240, 144 }, //1.666667
    { 5461, 192, 144 }, //1.333333
    { 5006, 176, 144 }, //1.222222
};
#define THUMBNAIL_SIZE_COUNT (sizeof(thumbnail_sizes)/sizeof(thumbnail_size_type))
#define DEFAULT_THUMBNAIL_SETTING 2
static uint32_t thumbnail_buffer_size = thumbnail_sizes[DEFAULT_THUMBNAIL_SETTING].width *
                                      thumbnail_sizes[DEFAULT_THUMBNAIL_SETTING].height *
                                      3/2;

#define THUMBNAIL_WIDTH   thumbnail_sizes[DEFAULT_THUMBNAIL_SETTING].width
#define THUMBNAIL_HEIGHT  thumbnail_sizes[DEFAULT_THUMBNAIL_SETTING].height
#define THUMBNAIL_BUFFER_SIZE   thumbnail_buffer_size

static const char* wb_lighting[] = {
    "minus1",       //CAMERA_WB_MIN_MINUS_1,
    "auto",         //CAMERA_WB_AUTO = 1, /* This list must match aeecamera.h*/
    "custom",       //CAMERA_WB_CUSTOM,
    "incandescent", //CAMERA_WB_INCANDESCENT,
    "fluorescent",   //CAMERA_WB_FLUORESCENT,
    "daylight",     //CAMERA_WB_DAYLIGHT,
    "cloudy",       //CAMERA_WB_CLOUDY_DAYLIGHT,
    "twilight",     //CAMERA_WB_TWILIGHT,
    "shade",        //CAMERA_WB_SHADE,
    "maxplus1"      //CAMERA_WB_MAX_PLUS_1
};

static const char* color_effects[] = {
    "off", //CAMERA_EFFECT_OFF = 1,  /* This list must match aeecamera.h */
    "mono", //CAMERA_EFFECT_MONO,
    "negative", //CAMERA_EFFECT_NEGATIVE,
    "solarize", //CAMERA_EFFECT_SOLARIZE,
    "sepia", //CAMERA_EFFECT_SEPIA,
    "posterize", //CAMERA_EFFECT_POSTERIZE,
    "whiteboard", //CAMERA_EFFECT_WHITEBOARD,
    "blackboard", //CAMERA_EFFECT_BLACKBOARD,
    "aqua", //CAMERA_EFFECT_AQUA,
    "maxplus" // CAMERA_EFFECT_MAX_PLUS_1
};

static const char* anti_banding_values[] = {
    "off",    //CAMERA_ANTIBANDING_OFF, as defined in qcamera/common/camera.h
    "60hz",    //CAMERA_ANTIBANDING_60HZ,
    "50hz",    //CAMERA_ANTIBANDING_50HZ,
    "auto",    //CAMERA_ANTIBANDING_AUTO,
    "max"        //CAMERA_MAX_ANTIBANDING,
};

static const char* isovalues[] = {
    "auto",
    "ISO_HJR",
    "ISO100",
    "ISO200",
    "ISO400",
    "ISO800"
};

static const char* autoexposurevalues[] = {
    "frameaverage",
    "centerweighted",
    "spotmetering"
};

static const char* ledflashvalues[] = {
    "off",
    "auto",
    "on"
};

static const char* autofocusvalues[] = {
    "normal",
    "macro",
    "auto"
};

#define MAX_COLOR_EFFECTS 10
#define MAX_WBLIGHTING_EFFECTS 9
#define MAX_ANTI_BANDING_VALUES    5
#define MAX_ZOOM_STEPS 6
#define MAX_AUTOEXPOSURE_VALUES 3
#define MAX_ISO_VALUES 6
#define MAX_LEDFLASH_VALUES 3
#define MAX_AUTOFOCUS_VALUES 3

#define POST_TAKE_PICTURE '1'
#define POST_OTHER '2'
#define POST_CANCEL_PICTURE '3'
#define POST_TAKE_RAW_SNAPSHOT '4'

#define MAX_SUPPORTED_RAW_WIDTH_2MP_YUV    3200 //1600*2 for YUV
#define MAX_SUPPORTED_RAW_WIDTH_3MP_BAYER  2064
#define MAX_SUPPORTED_RAW_WIDTH_5MP_BAYER  2608
#define MAX_SUPPORTED_RAW_HEIGHT_2MP_YUV   1200
#define MAX_SUPPORTED_RAW_HEIGHT_3MP_BAYER 1544
#define MAX_SUPPORTED_RAW_HEIGHT_5MP_BAYER 1960

static unsigned clp2(unsigned x) {
    x = x - 1;
    x = x | (x >> 1);
    x = x | (x >> 2);
    x = x | (x >> 4);
    x = x | (x >> 8);
    x = x | (x >>16);
    return x + 1;
}

static enum {
    SENSOR_2MP_YUV = 0,
    SENSOR_3MP_BAYER,
    SENSOR_5MP_BAYER,
    SENSOR_TYPE_MAX
} sensor_type;

static const bool afSupport[] = {
    FALSE, //SENSOR_2MP_YUV
    FALSE, //SENSOR_3MP_BAYER
    TRUE,  //SENSOR_5MP_BAYER
    FALSE //SENSOR_TYPE_MAX
};

static const int max_supported_snapshot_width [] = {
    1600,  // 2mp yuv
    2048,  // 3mp bayer
    2592,  // 5mp bayer
    1600   // fall back option
};

static const int max_supported_snapshot_height [] = {
    1200,  // 2mp yuv
    1536,  // 3mp bayer
    1944,  // 5mp bayer
    1200  // fall back option
};
static int32_t prevWidth = 0;
static int exif_table_numEntries = 0;
#define MAX_EXIF_TABLE_ENTRIES 7
exif_tags_info_t exif_data[MAX_EXIF_TABLE_ENTRIES];


static inline void print_time() {
#if PRINT_TIME
    struct timeval time;
    gettimeofday(&time, NULL);
    LOGV("time: %lld us.", time.tv_sec * 1000000LL + time.tv_usec);
#endif
}

#define LIKELY( exp )       (__builtin_expect( (exp) != 0, true  ))
#define UNLIKELY( exp )     (__builtin_expect( (exp) != 0, false ))

#if DLOPEN_LIBMMCAMERA == 1
    /* Function pointers*/

    int (*LINK_launch_cam_conf_thread)(void);

    int (*LINK_wait_cam_conf_thread)(void);

    int (*LINK_join_cam_conf_thread)(void);

    void* (*LINK_cam_conf)(void *data);

    void * (*LINK_cam_frame)(void *data);

    unsigned char (*LINK_jpeg_encoder_init)();

    void (*LINK_jpeg_encoder_join)();

    unsigned char (*LINK_jpeg_encoder_encode)(const char* file_name,
                   const cam_ctrl_dimension_t *dimen,
                   const unsigned char* thumbnailbuf, int thumbnailfd,
                   const unsigned char* snapshotbuf, int snapshotfd,
                   common_crop_t *cropInfo, exif_tags_info_t *exif_data, int exif_table_numEntries);

    void (**LINK_camframe_callback)(struct msm_frame *frame);

    void (*LINK_camframe_terminate)(void);

    void (**LINK_jpegfragment_callback)(uint8_t *buff_ptr, uint32_t buff_size);

    void (**LINK_jpeg_callback)(void);

    void (**LINK_camframe_timeout_callback)(void);

    unsigned char (*LINK_jpeg_encoder_setMainImageQuality)(uint32_t quality);

    int (*LINK_launch_camafctrl_thread)(void *data);

    void* (*LINK_release_camafctrl_thread)(void);

#endif
}

#include "QualcommCameraHardware.h"

namespace android {

static Mutex singleton_lock;
static void mm_camframe_callback(struct msm_frame *frame);
static void receivejpegfragment_callback(uint8_t *buff_ptr,
                                         uint32_t buff_size);
static void receivejpeg_callback(void);
static unsigned char *hal_mmap (uint32_t size, int *pmemFd);
static int hal_munmap (int pmem_fd, void *addr, size_t size);
static void camf_timeout_cb(void);

static unsigned char *hal_mmap (uint32_t size, int *pmemFd) {
    void  *ret; /* returned virtual address */
    int   pmem_fd   = 0;

    pmem_fd = open("/dev/pmem_adsp", O_RDWR);

    if (pmem_fd < 0) {
        LOGI("do_mmap: Open device /dev/pmem_adsp failed!\n");
        return NULL;
    }

    /* to make it page size aligned */
    size = (size + 4095) & (~4095);
    LOGV("do_mmap: pmem mmap size:%ld\n",size);

    ret = mmap(NULL,
               size,
               PROT_READ    | PROT_WRITE,
               MAP_SHARED,
               pmem_fd,
               0);

    if (ret == MAP_FAILED) {
        LOGI("do_mmap: pmem mmap() failed: %s (%d)\n", strerror(errno), errno);
        return NULL;
    }

    *pmemFd = pmem_fd;
    return (unsigned char *)ret;
}

static int hal_munmap (int pmem_fd, void *addr, size_t size) {
    int rc;

    size = (size + 4095) & (~4095);
    LOGV("munmapped size = %d, virt_addr = 0x%x\n",
        size, (uint32_t)addr);

    rc = (munmap(addr, size));

    close(pmem_fd);
    pmem_fd = -1;

    return rc;
}

enum surf_type{
    MSM7625 = 0,
    MSM7627,
    MSM7630,
    QSD8250,
    QSD8650,
    UNAVAILABLE
};


struct surf_map {
    const char * const str;
    surf_type surfType;
};

static surf_map surfs[] = {
    {"msm7625", MSM7625},
    {"msm7627", MSM7627},
    {"msm7630", MSM7630},
    {"qsd8250", QSD8250},
    {"qsd8650", QSD8650}
};

static surf_type find_surf_type(){
    char value[PROPERTY_VALUE_MAX];
    property_get("ro.product.device",value," ");
    int count = sizeof(surfs)/sizeof(surf_map);
    int i = 0;
    for(i=0;i<count;i++){
        if(!strncmp(value, surfs[i].str, strlen(surfs[i].str))){
            return surfs[i].surfType;
        }
    }
    return UNAVAILABLE;
}

static surf_type surfType = UNAVAILABLE;



QualcommCameraHardware::QualcommCameraHardware()
    : mParameters(),
    mPreviewHeight(-1),
    mPreviewWidth(-1),
    mRawHeight(-1),
    mRawWidth(-1),
    mCameraState(QCS_IDLE),
    mShutterCallback(0),
    mRawPictureCallback(0),
    mJpegPictureCallback(0),
    mPictureCallbackCookie(0),
    mAutoFocusCallback(0),
    mAutoFocusCallbackCookie(0),
    mAutoFocusThreadRunning(false),
    mPreviewCallback(0),
    mPreviewCallbackCookie(0),
    mRecordingCallback(0),
    mRecordingCallbackCookie(0),
    mPreviewFrameSize(0),
    mRawSize(0),
    mPreviewstatus(0),
    mbrightness(0),
    mZoomValueCurr(1),
    mZoomValuePrev(1),
    mZoomInitialised(FALSE),
    mCameraRunning(FALSE),
    mRawSnapshotSize(0)
{
    LOGV("constructor E");
    {
        char env[PROP_VALUE_MAX];
        int len = __system_property_get("libcamera.debug.wait", env);
        if (len) {
            int wait = atoi(env);
            LOGE("PID %d (sleep %d seconds)",
                getpid(), wait);
            sleep(wait);
        }
    }
    LOGV("constructor X");
}

static int camerafd;
static cam_parm_info_t pZoom;
struct crop_info cropInfo;
common_crop_t cropInfo_s;
pthread_t frame_thread , handler_thread, w_thread;
static struct msm_frame frames[PREVIEW_FRAMES_NUM];
static cam_ctrl_dimension_t *dimension = NULL;
static int pmemThumbnailfd = 0, pmemSnapshotfd = 0;
static unsigned char *thumbnail_buf, *main_img_buf;
static int handler_request[2];
static int camera_running;
int8_t mCurrentPreviewEffectValue;
config3a_wb_t mCurrentWBLightingMode;
camera_antibanding_type mCurrentAntiBandingMode;
led_mode_t mCurrentLedflashValue;
int8_t mCurrentLensshadingValue;
camera_auto_exposure_mode_type mCurrentAutoexposureValue;
camera_iso_mode_type mCurrentISOValue;

void QualcommCameraHardware::initDefaultParameters() {
    CameraParameters p;
    mReusePreviewBuffers = 0;
    // List supported picture size values
    p.set("picture-size-values", "5MP,QXGA,HD1080,UXGA,WXGA,HD720,XGA,"\
        "SVGA,WVGA,VGA,CIF,QVGA,QCIF");

    // List supported antibanding values
    p.set("antibanding-values",
        "off,50hz,60hz,auto");

    // List supported effects:
    p.set("effect-values", "off,mono,negative,solarize,pastel,mosaic,resize,"
          "sepia,posterize,whiteboard,blackboard,aqua");

    // List supported exposure-offset:
    p.set("exposure-offset-values",
        "0,1,2,3,4,5,6,7,8,9,10");

    // List of whitebalance values
    p.set("whitebalance-values",
        "auto,custom,incandescent,fluorescent,daylight,cloudy,twilight,shade");

    // List of supported picture types (jpeg/raw/..)
    p.set("picture-format-values", "jpeg,raw");

    // List of Led flash modes
    p.set("ledflash-values", "off,auto,on");

    preview_size_type* ps = &preview_sizes[DEFAULT_PREVIEW_SETTING];
    p.setPreviewSize(ps->width, ps->height);

    // List of ISO values
    p.set("iso-values", "auto,ISO_HJR,ISO100,ISO200,ISO400,ISO800");

    // List of Auto exposure modes
    p.set("exposure-values", "frameaverage,centerweighted,spotmetering");

    // List of Lens shading values
    p.set("lensshading-values", "enable,disable");

    // List of AF mode values
    p.set("autofocus-values", "normal,macro,auto");

    //find surf type
    surfType = find_surf_type();
    //List of recording modes
    switch(surfType){
        case MSM7625:
            p.set("video-quality-values", "QVGA,QCIF");
            break;
        default:
            p.set("video-quality-values", "WVGA,VGA,CIF,QVGA,QCIF");
            break;
    }

    /**********INITIALIZING CAMERA DIMENSIONS********/
    dimension = (cam_ctrl_dimension_t *)malloc(sizeof(cam_ctrl_dimension_t));
    if (!dimension) {
        LOGE("main: malloc failed!\n");
        return ;
    }
    memset(dimension, 0, sizeof(cam_ctrl_dimension_t));
    memset(&cropInfo_s, 0, sizeof(common_crop_t));
    cropInfo.len = sizeof(common_crop_t);
    cropInfo.info = &cropInfo_s;

    dimension->picture_width       = PICTURE_WIDTH;
    dimension->picture_height      = PICTURE_HEIGHT;
    dimension->display_width       = ps->width;
    dimension->display_height      = ps->height;
    dimension->ui_thumbnail_width  = THUMBNAIL_WIDTH;
    dimension->ui_thumbnail_height = THUMBNAIL_HEIGHT;

    p.setPictureSize(dimension->picture_width, dimension->picture_height );
    // Set default values
    p.set("effect", "off");
    p.set("whitebalance", "auto");
    p.set("antibanding", "off");
    p.set("luma-adaptation", "18");
    p.set("zoom", "0");
    p.set("jpeg-quality", "85");
    p.set("iso", "auto");
    p.set("exposure", "frameaverage");
    p.set("ledflash", "off");
    p.set("lensshading", "enable");
    p.set("autofocus", "auto");
    p.set("max-zoom-value", "0");
    p.set("preview-frame-rate", 10);
    p.set("picture-format", "jpeg");
    p.set("preview-format","yuv420sp");

    switch(surfType){
        case MSM7625:
            p.set("video-quality", "QVGA");
            break;
        default:
            p.set("video-quality", "WVGA");
            break;
    }

    if (setParameters(p) != NO_ERROR) {
        LOGE("Failed to set default parameters?!");
    }
    /*Initialize the sensor_type */
    sensor_type = SENSOR_TYPE_MAX;

    initCameraFeatures();

    /* Initialize the  camf_timeout_flag*/
    Mutex::Autolock l(&mCamfTimeout);
    camf_timeout_flag = FALSE;
}

#define ROUND_TO_PAGE(x)  (((x)+0xfff)&~0xfff)

void * handler_function(void *data) {
    LOGV("Handle the requests coming from the take picture layer");
    int n;
    int exit_flag=0;
    unsigned char request = 0;
    do {
        LOGV("Waiting for read request");
        n = read(handler_request[0], &request, 1);
        if(n <= 0) {
            LOGV("Read from pipe failed");
            break;
        }
        switch(request)
        {
            case POST_TAKE_PICTURE:
            {
                LOGV("Read character take picture");
                sp<QualcommCameraHardware> obj =
                    QualcommCameraHardware::getInstance();
                if (obj!=NULL) {
                    obj->receiveRawPicture();
                } else {
                    LOGV("Object already destroyed");
                    exit_flag  = 1;
                }
                break;
            }
            case POST_TAKE_RAW_SNAPSHOT :
            {
                LOGV("Read character take raw snapshot");
                sp<QualcommCameraHardware> obj =
                    QualcommCameraHardware::getInstance();
                if (obj!=NULL) {
                    obj->receiveRawSnapshot();
                } else {
                    LOGV("Object already destroyed");
                    exit_flag  = 1;
                }
                break;
            }
            case POST_OTHER:
            {
                LOGV("Support for other handler may be added here in future");
                exit_flag = 1;
                break;
            }

            case POST_CANCEL_PICTURE:
            {
                LOGV("Read character cancel picture");
                exit_flag = 1;
                break;
            }
            default:
            {
                LOGV("Read character & exit the thread");
                exit_flag = 1;
                break;
            }
        }
    } while(exit_flag != 1);

    LOGV("Picture Handler exiting");
    close(handler_request[0]);
    return 0;
}

void *opencamerafd(void *data) {
    camerafd = open(MSM_CAMERA_CONTROL, O_RDWR);
    return NULL;
}


bool QualcommCameraHardware::startCameraIfNecessary() {
    if ((pthread_create(&w_thread, NULL, opencamerafd, NULL)) != 0) {
        LOGE("Camera open thread creation failed");
        return FALSE;
    }

#if DLOPEN_LIBMMCAMERA == 1
    LOGV("loading libqcamera");
    libqcamera = ::dlopen("libqcamera.so", RTLD_NOW);
    if (!libqcamera) {
        LOGE("FATAL ERROR: could not dlopen libqcamera.so: %s", dlerror());
        return FALSE;
    }

    *(void **)&LINK_cam_frame = ::dlsym(libqcamera, "cam_frame");

    *(void **)&LINK_camframe_terminate =
        ::dlsym(libqcamera, "camframe_terminate");

    *(void **)&LINK_launch_cam_conf_thread =
        ::dlsym(libqcamera, "launch_cam_conf_thread");

    *(void **)&LINK_wait_cam_conf_thread =
        ::dlsym(libqcamera, "wait_cam_conf_ready");

    *(void **)&LINK_join_cam_conf_thread =
        ::dlsym(libqcamera, "release_cam_conf_thread");

    *(void **)&LINK_cam_conf =
        ::dlsym(libqcamera, "cam_conf");

    *(void **)&LINK_jpeg_encoder_init =
        ::dlsym(libqcamera, "jpeg_encoder_init");

    *(void **)&LINK_jpeg_encoder_encode =
        ::dlsym(libqcamera, "jpeg_encoder_encode");

    *(void **)&LINK_jpeg_encoder_join =
        ::dlsym(libqcamera, "jpeg_encoder_join");

    *(void **)&LINK_camframe_callback =
        ::dlsym(libqcamera, "camframe_callback");

    *LINK_camframe_callback = mm_camframe_callback;

    *(void **)&LINK_jpegfragment_callback =
        ::dlsym(libqcamera, "jpegfragment_callback");

    *LINK_jpegfragment_callback = receivejpegfragment_callback;

    *(void **)&LINK_jpeg_callback =
        ::dlsym(libqcamera, "jpeg_callback");

    *LINK_jpeg_callback = receivejpeg_callback;

    *(void **)&LINK_camframe_timeout_callback =
        ::dlsym(libqcamera, "camframe_timeout_callback");

    *LINK_camframe_timeout_callback = camf_timeout_cb;

    *(void**)&LINK_jpeg_encoder_setMainImageQuality =
        ::dlsym(libqcamera, "jpeg_encoder_setMainImageQuality");

    *(void**)&LINK_launch_camafctrl_thread =
        ::dlsym(libqcamera, "launch_camafctrl_thread");

    *(void**)&LINK_release_camafctrl_thread =
        ::dlsym(libqcamera, "release_camafctrl_thread");

#endif // DLOPEN_LIBMMCAMERA == 1

    if (pthread_join(w_thread, NULL) != 0) {
        LOGE("Camera open thread exit failed");
        return FALSE;
    }

    if (camerafd < 0) {
        LOGE("interface_init: msm_camera opened failed!\n");
        return FALSE;
    }

    if ((LINK_launch_cam_conf_thread()) != 0) {
        LOGE("Config thread creation failed\n");
        return FALSE;
    }
    LOGV("init camera: initializing camera");

    if(pipe(handler_request) < 0) {
        LOGV("pipe creation failed for handler requests\n");
        return FALSE;
    }

    if (LINK_wait_cam_conf_thread())
        return FALSE;

    if((pthread_create(&handler_thread,
                       NULL,
                       handler_function,
                       NULL))!=0)
    {
        LOGE("Handler thread creation failed\n");
        return FALSE;
    }
    camera_running = 1;

    sp<CameraHardwareInterface> p = singleton.promote();
    if (UNLIKELY(p == 0)) {
        LOGE("camera object has been destroyed--returning immediately");
        return FALSE;
    }

    return TRUE;
}

status_t QualcommCameraHardware::dump(int fd,
                                      const Vector<String16>& args) const
{
    const size_t SIZE = 256;
    char buffer[SIZE];
    String8 result;

    // Dump internal primitives.
    result.append("QualcommCameraHardware::dump: state (%d)\n", mCameraState);
    snprintf(buffer, 255, "preview width(%d) x height (%d)\n",
        mPreviewWidth, mPreviewHeight);
    result.append(buffer);
    snprintf(buffer, 255, "raw width(%d) x height (%d)\n",
        mRawWidth, mRawHeight);
    result.append(buffer);
    snprintf(buffer, 255, "preview frame size(%d), raw size (%d),"\
             "jpeg size (%d) and jpeg max size (%d)\n", mPreviewFrameSize,
             mRawSize, mJpegSize, mJpegMaxSize);
    result.append(buffer);
    write(fd, result.string(), result.size());

    // Dump internal objects.
    if (mPreviewHeap != 0) {
        mPreviewHeap->dump(fd, args);
    }
    if (mRawHeap != 0) {
        mRawHeap->dump(fd, args);
    }
    if (mJpegHeap != 0) {
        mJpegHeap->dump(fd, args);
    }
    mParameters.dump(fd, args);
    return NO_ERROR;
}

static bool native_set_afmode(int camfd, isp3a_af_mode_t af_type)
{
    int rc;
    struct msm_ctrl_cmd ctrlCmd;
    bool retVal = FALSE;

    ctrlCmd.timeout_ms = 5000;
    ctrlCmd.type = CAMERA_SET_PARM_AUTO_FOCUS;
    ctrlCmd.length = sizeof(af_type);
    ctrlCmd.value = &af_type;
    ctrlCmd.resp_fd = camfd; // FIXME: this will be put in by the kernel

    if ((rc = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0)
        LOGE("native_set_afmode: ioctl fd %d error %s\n",
             camfd,
             strerror(errno));

    LOGV("native_set_afmode: ctrlCmd.status == %d\n", ctrlCmd.status);
    retVal = ( (rc >= 0) && (ctrlCmd.status == CAMERA_EXIT_CB_DONE) );
    return retVal;
}

static bool native_cancel_afmode(int camfd)
{
    int rc;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = 5000;
    ctrlCmd.type = CAMERA_AUTO_FOCUS_CANCEL;
    ctrlCmd.length = 0;
    ctrlCmd.resp_fd = camfd;

    if ((rc = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0)
        LOGE("native_cancel_afmode: ioctl fd %d error %s\n",
             camfd,
             strerror(errno));
    return rc >= 0;
}

unsigned char QualcommCameraHardware::native_set_dimension (int camfd,
                                                            void *pDim)
{
    unsigned char rc = TRUE;
    int ioctlRetVal;
    struct msm_ctrl_cmd ctrlCmd;

    cam_ctrl_dimension_t *pDimension = (cam_ctrl_dimension_t *)pDim;

    ctrlCmd.type         = CAMERA_SET_PARM_DIMENSION;
    ctrlCmd.timeout_ms   = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.length       = sizeof(cam_ctrl_dimension_t);
    ctrlCmd.value        = pDimension;
    ctrlCmd.resp_fd      = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
          &ctrlCmd)) < 0)
    {
        LOGE("native_set_dimension: ioctl failed..."\
             "ioctl return value is %d \n", ioctlRetVal);
        rc = FALSE;
    }

    memcpy(pDimension,
           (cam_ctrl_dimension_t *)ctrlCmd.value,
           sizeof(cam_ctrl_dimension_t));

    rc = ctrlCmd.status;

    return rc;
}


void QualcommCameraHardware::reg_unreg_buf(int camfd,
                                           int width,
                                           int height,
                                           int pmempreviewfd,
                                           unsigned char *prev_buf,
                                           int pmem_type,
                                           unsigned char unregister,
                                           unsigned char active)
{
    uint32_t y_size;
    struct msm_pmem_info pmemBuf;
    uint32_t ioctl_cmd;
    int ioctlRetVal;

    y_size    = width * height;

    pmemBuf.type     = pmem_type;
    pmemBuf.fd       = pmempreviewfd;
    pmemBuf.vaddr    = prev_buf;
    pmemBuf.y_off    = 0;
    pmemBuf.cbcr_off = PAD_TO_WORD(y_size);
    pmemBuf.active   = active;

    if (pmem_type == MSM_PMEM_RAW_MAINIMG)
        pmemBuf.cbcr_off = 0;

    if ( unregister ) {
        ioctl_cmd = MSM_CAM_IOCTL_UNREGISTER_PMEM;
    } else {
        ioctl_cmd = MSM_CAM_IOCTL_REGISTER_PMEM;
    }

    LOGV("Entered reg_unreg_buf: camfd = %d, ioctl_cmd = %d,"\
         "pmemBuf.cbcr_off=%d, active=%d\n", camfd, ioctl_cmd,
         pmemBuf.cbcr_off, active);
    if ((ioctlRetVal = ioctl(camfd, ioctl_cmd, &pmemBuf)) < 0) {
        LOGE("reg_unreg_buf: MSM_CAM_IOCTL_(UN)REGISTER_PMEM ioctl"\
             "failed... ioctl return value is %d \n", ioctlRetVal);
    }

}

unsigned char QualcommCameraHardware::native_register_preview_bufs(
    int camfd,
    void *pDim,
    struct msm_frame *frame,
    unsigned char active)
{
    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *)pDim;
    LOGV("dimension->display_width = %d, display_height = %d\n",
        dimension->display_width, dimension->display_height);

    reg_unreg_buf(camfd,
        dimension->display_width,
        dimension->display_height,
        frame->fd,
        (unsigned char *)frame->buffer,
        MSM_PMEM_OUTPUT2,
        FALSE,
        active);

    return TRUE;
}

unsigned char QualcommCameraHardware::native_unregister_preview_bufs(
    int camfd,
    void *pDim,
    int pmempreviewfd,
    unsigned char *prev_buf)
{
    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *)pDim;

    reg_unreg_buf(camfd,
        dimension->display_width,
        dimension->display_height,
        pmempreviewfd,
        prev_buf,
        MSM_PMEM_OUTPUT2,
        TRUE,
        TRUE);

    return TRUE;
}

unsigned char QualcommCameraHardware::native_start_preview(int camfd) {
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_START_PREVIEW;
    ctrlCmd.length     = 0;
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd    = camfd;

    ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd);
    if(ioctlRetVal < 0) {
        LOGE("native_start_preview: MSM_CAM_IOCTL_CTRL_COMMAND failed."\
             "ioctlRetVal=%d \n", ioctlRetVal);
        ioctlRetVal = ctrlCmd.status;
        return FALSE;
    }
    return TRUE;
}

unsigned char QualcommCameraHardware::native_register_raw_snapshot_bufs(
    int camfd,
    void *pDim,
    int pmemsnapshotfd,
    unsigned char * main_img_buf)
{
    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *) pDim;

    int y_off = 0;

    /* For original snapshot */
    reg_unreg_buf(camfd, dimension->raw_picture_width,
        dimension->raw_picture_height,
        pmemsnapshotfd, main_img_buf, MSM_PMEM_RAW_MAINIMG, FALSE, TRUE);

    return TRUE;
}

unsigned char QualcommCameraHardware::native_register_snapshot_bufs(
    int camfd,
    void *pDim,
    int pmemthumbnailfd,
    int pmemsnapshotfd,
    unsigned char *thumbnail_buf,
    unsigned char *main_img_buf)
{
    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *)pDim;

    reg_unreg_buf(camfd,
        dimension->thumbnail_width,
        dimension->thumbnail_height,
        pmemthumbnailfd,
        thumbnail_buf,
        MSM_PMEM_THUMBAIL,
        FALSE,
        TRUE);

    /* For original snapshot*/
    reg_unreg_buf(camfd,
        dimension->orig_picture_dx,
        dimension->orig_picture_dy,
        pmemsnapshotfd,
        main_img_buf,
        MSM_PMEM_MAINIMG,
        FALSE,
        TRUE);

    return TRUE;
}

unsigned char QualcommCameraHardware::native_unregister_raw_snapshot_bufs(
    int camfd,
    void *pDim,
    int pmemSnapshotfd,
    unsigned char * main_img_buf)
{
    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *) pDim;

    int y_off = 0;
    /* For original snapshot */
    reg_unreg_buf(camfd, dimension->raw_picture_width,
        dimension->raw_picture_height,
        pmemSnapshotfd, main_img_buf, MSM_PMEM_RAW_MAINIMG, TRUE, TRUE);

    return TRUE;
}

unsigned char QualcommCameraHardware::native_unregister_snapshot_bufs(
    int camfd,
    void *pDim,
    int pmemThumbnailfd,
    int pmemSnapshotfd,
    unsigned char *thumbnail_buf,
    unsigned char *main_img_buf)
{
    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *)pDim;

    reg_unreg_buf(camfd,
        dimension->thumbnail_width,
        dimension->thumbnail_height,
        pmemThumbnailfd,
        thumbnail_buf,
        MSM_PMEM_THUMBAIL,
        TRUE,
        TRUE);

    /* For original snapshot*/
    reg_unreg_buf(camfd,
        dimension->orig_picture_dx,
        dimension->orig_picture_dy,
        pmemSnapshotfd,
        main_img_buf,
        MSM_PMEM_MAINIMG,
        TRUE,
        TRUE);

    return TRUE;
}

unsigned char QualcommCameraHardware::native_get_picture (int camfd,
    struct crop_info *cropInfo)
{
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;

    struct crop_info *pCrop = (struct crop_info *)cropInfo;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.length     = pCrop->len;
    ctrlCmd.value      = pCrop->info;
    ctrlCmd.resp_fd    = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_GET_PICTURE, &ctrlCmd)) < 0) {
        LOGE("native_get_picture: MSM_CAM_IOCTL_GET_PICTURE failed... ioctl "\
             "return value is %d \n", ioctlRetVal);
        ioctlRetVal = ctrlCmd.status;
        return FALSE;
    }

    return TRUE;
}


unsigned char QualcommCameraHardware::native_stop_preview (int camfd)
{
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;
    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_STOP_PREVIEW;
    ctrlCmd.length     = 0;
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd    = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0){
        LOGE("native_stop_preview: ioctl failed. ioctl return value is %d \n",
             ioctlRetVal);
        ioctlRetVal = ctrlCmd.status;
        return FALSE;
    }

    return TRUE;
}

unsigned char QualcommCameraHardware::native_start_raw_snapshot(int camfd)
{
    int ret;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type = CAMERA_START_RAW_SNAPSHOT;
    ctrlCmd.length = 0;
    ctrlCmd.value = NULL;
    ctrlCmd.resp_fd = camfd;

    if ((ret = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0) {
        LOGE("native_start_raw_snapshot: ioctl failed. ioctl return value "\
             "is %d \n", ret);
        ret = ctrlCmd.status;
        return FALSE;
    }
    return TRUE;
}

unsigned char QualcommCameraHardware::native_prepare_snapshot(int camfd)
{
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type       = CAMERA_PREPARE_SNAPSHOT;
    ctrlCmd.length     = 0;
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd = camfd;

    ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd);
    if (ioctlRetVal < 0) {
        LOGE("native_prepare_snapshot: ioctl failed. ioctl return value is %d",
                                                              ioctlRetVal);
        return FALSE;
    }
    return TRUE;
}

unsigned char QualcommCameraHardware::native_start_snapshot (int camfd)
{
    int ioctlRetVal;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_START_SNAPSHOT;
    ctrlCmd.length     = 0;
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd    = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0){
        LOGE("native_start_snapshot: ioctl failed. ioctl return value is"\
             "%d \n", ioctlRetVal);
        ioctlRetVal = ctrlCmd.status;
        return FALSE;
    }
    return TRUE;
}

    unsigned char QualcommCameraHardware::native_stop_snapshot (int camfd)
    {
    int ioctlRetVal;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_STOP_SNAPSHOT;
    ctrlCmd.length     = 0;
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd    = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0){
        LOGE("native_stop_snapshot: ioctl failed. ioctl return value is %d \n",
             ioctlRetVal);
        return FALSE;
    }
    return TRUE;
}

unsigned char QualcommCameraHardware::native_jpeg_encode (
    void *pDim,
    int pmemThumbnailfd,
    int pmemSnapshotfd,
    unsigned char *thumbnail_buf,
    unsigned char *main_img_buf,
    void *pCrop)
{
    char jpegFileName[256] = {0};
    static int snapshotCntr = 0;

    cam_ctrl_dimension_t *dimension = (cam_ctrl_dimension_t *)pDim;
    common_crop_t *cropInfo = (common_crop_t *)pCrop;

    sprintf(jpegFileName, "snapshot_%d.jpg", ++snapshotCntr);

    LOGV("native_jpeg_encode , current jpeg main img quality =%d",
         mParameters.getJpegMainimageQuality());
    if ( !LINK_jpeg_encoder_setMainImageQuality(
            mParameters.getJpegMainimageQuality())) {
            LOGE("native_jpeg_encode set jpeg main image quality "\
                 ":%d@%s: jpeg_encoder_encode failed.\n",__LINE__, __FILE__);
        return FALSE;
    }

    if ( !LINK_jpeg_encoder_encode(jpegFileName, dimension,
            thumbnail_buf, pmemThumbnailfd,
            main_img_buf, pmemSnapshotfd, cropInfo, exif_data, exif_table_numEntries )) {
        LOGV("native_jpeg_encode:%d@%s: jpeg_encoder_encode failed.\n",
             __LINE__, __FILE__);
        return FALSE;
    }
    return TRUE;
}

static int frame_count = 1;
static struct msm_frame  lastframe ;

bool QualcommCameraHardware::initPreview() {
    int cnt = 0;
    LOGV("initPreview: preview size=%dx%d", mPreviewWidth, mPreviewHeight);

    // Init the SF buffers
    mPreviewFrameSize = mPreviewWidth * mPreviewHeight * 3/2;
    if (mReusePreviewBuffers == 0)
	{
       mPreviewHeap = new PreviewPmemPool(kRawFrameHeaderSize +
                                          mPreviewWidth * mPreviewHeight * 3/2,
                                          kPreviewBufferCount,
                                          mPreviewFrameSize,
                                          kRawFrameHeaderSize,
                                          "preview");
    }

    if(native_set_dimension(camerafd, dimension) == TRUE) {
        LOGV("Determine the sensor type, if not determined (%d)", sensor_type);
        if(sensor_type == SENSOR_TYPE_MAX)
        {
            switch ( dimension->raw_picture_height )
            {
                case MAX_SUPPORTED_RAW_HEIGHT_2MP_YUV :
                    sensor_type = SENSOR_2MP_YUV;
                    LOGV("camera sensor connected : SENSOR_2MP_YUV");
                break;
                case MAX_SUPPORTED_RAW_HEIGHT_3MP_BAYER :
                    sensor_type = SENSOR_3MP_BAYER;
                    LOGV("camera sensor connected : SENSOR_3MP_BAYER");
                break;
                case MAX_SUPPORTED_RAW_HEIGHT_5MP_BAYER :
                    sensor_type = SENSOR_5MP_BAYER;
                    LOGV("camera sensor connected : SENSOR_5MP_BAYER");
                break;
                default :
                    sensor_type = SENSOR_2MP_YUV;
                    LOGV("default to : SENSOR_2MP_YUV");
            }
        }

        LOGI("hal display_width = %d height = %d\n",
            (int)dimension->display_width, (int)dimension->display_height);
        frame_size= (dimension->display_width *
                     dimension->display_height * 3/2);
        unsigned char activeBuffer;

        for (cnt = 0; cnt < PREVIEW_FRAMES_NUM; cnt++) {
            frames[cnt].fd = mPreviewHeap->mHeapnew[cnt]->heapID();
            frames[cnt].buffer =
                (unsigned long)mPreviewHeap->mHeapnew[cnt]->base();
            LOGE("hal_mmap #%d start = %x end = %x",
                (int)cnt, (int)frames[cnt].buffer,
                (int)(frames[cnt].buffer + frame_size - 1));

            frames[cnt].y_off = 0;
            frames[cnt].cbcr_off = dimension->display_width *
                                   dimension->display_height;
            if (frames[cnt].buffer == 0) {
                LOGV("main: malloc failed!\n");
                return 0;
            }

            if (cnt == PREVIEW_FRAMES_NUM-1) {
                activeBuffer = FALSE;
            } else {
                activeBuffer = TRUE;
            }
            frames[cnt].path = MSM_FRAME_ENC;

            LOGV("do_mmap pbuf = 0x%x, pmem_fd = %d, active = %d\n",
            (unsigned int)frames[cnt].buffer, frames[cnt].fd, activeBuffer);

            native_register_preview_bufs(camerafd,
                                         dimension,
                                         &frames[cnt],
                                         activeBuffer);
        }
    }

    if (frame_count ==1) {
        frame_count--;
        lastframe = frames[PREVIEW_FRAMES_NUM-1];
        pthread_create(&frame_thread,
                       NULL,
                       LINK_cam_frame,
                       &frames[PREVIEW_FRAMES_NUM-1]);
    }
    return true;
}

void QualcommCameraHardware::deinitPreview() {
    mPreviewHeap = NULL;
}

static int pict_count = 1;

bool QualcommCameraHardware::initRawSnapshot() {
    LOGV("QualcommCameraHardware::initRawSnapshot ");

    if ((native_set_dimension(camerafd, dimension) != TRUE)) {
        return FALSE;
    }

    mRawSnapshotSize = dimension->raw_picture_height *
                       dimension->raw_picture_width;
    LOGV("raw_snapshot_buffer_size = %d, raw_picture_height = %d, "\
         "raw_picture_width = %d",
          mRawSnapshotSize, dimension->raw_picture_height,
          dimension->raw_picture_width);

    main_img_buf = hal_mmap(mRawSnapshotSize, &pmemSnapshotfd);
    LOGV("hal_mmap raw snapshot pbuf = 0x%x, pmem_fd = %d\n",
         (unsigned int)main_img_buf, pmemSnapshotfd);

    if (main_img_buf == NULL) {
        LOGE("initrawsnapshot : ERROR cannot allocate main memory");
        return false;
    }
    native_register_raw_snapshot_bufs(camerafd, dimension,
                                      pmemSnapshotfd, main_img_buf);

    LOGV("initRawSnapshot X success");
    return true;
}

bool QualcommCameraHardware::initRaw(bool initJpegHeap) {
    uint32_t picture_aspect_ratio;
    uint8_t thumb_index;
    char value[PROPERTY_VALUE_MAX];
    LOGV("initRaw E");

    if ( mRawWidth > max_supported_snapshot_width[sensor_type] ||
         mRawHeight > max_supported_snapshot_height[sensor_type] ) {
        LOGE("Requested snapshot dimensions (%d x %d) exceed maximum"
             " sensor supported snapshot dimensions(%d x %d)", mRawWidth,
             mRawHeight,
             max_supported_snapshot_width[sensor_type],
             max_supported_snapshot_height[sensor_type]);

        mRawWidth = max_supported_snapshot_width[sensor_type];
        mRawHeight = max_supported_snapshot_height[sensor_type];
    }

    LOGV("initRaw: picture size=%dx%d", mRawWidth, mRawHeight);
    dimension->picture_width   = mRawWidth;
    dimension->picture_height  = mRawHeight;

    LOGV(" Determine the thumbnail dimensions");
    picture_aspect_ratio = (mRawWidth * Q12) / mRawHeight;
    thumb_index = DEFAULT_THUMBNAIL_SETTING;
    for(int i = 0; i < THUMBNAIL_SIZE_COUNT; i++ )
    {
        if(thumbnail_sizes[i].aspect_ratio == picture_aspect_ratio)
        {
            thumb_index = i;
            break;
        }
    }
    dimension->ui_thumbnail_width  = thumbnail_sizes[thumb_index].width;
    dimension->ui_thumbnail_height = thumbnail_sizes[thumb_index].height;
    thumbnail_buffer_size = dimension->ui_thumbnail_width * dimension->ui_thumbnail_height * 3/2;
    LOGV("initRaw: Thumbnail Dimensions are %d x %d",
                dimension->ui_thumbnail_width,
                 dimension->ui_thumbnail_height);

    if ((native_set_dimension(camerafd, dimension) != TRUE)) {
        return FALSE;
    }

    mRawSize = mRawWidth * mRawHeight * 1.5 ;
    property_get("ro.product.device",value," ");

    if(!strcmp(value,"msm7627_surf") || !strcmp(value,"msm7625_surf"))
        mJpegMaxSize = CEILING16(mRawWidth) * CEILING16(mRawHeight) * 1.5;
    else
        mJpegMaxSize = mRawWidth * mRawHeight * 1.5;

    LOGV("initRaw: clearing old mJpegHeap.");
    mJpegHeap = NULL;

    LOGV("initRaw: initializing mRawHeap.");
    mRawHeap = new RawPmemPool("/dev/pmem_adsp",
                               kRawFrameHeaderSize + mJpegMaxSize,
                               kRawBufferCount,
                               mRawSize,
                               kRawFrameHeaderSize,
                               "snapshot camera");

    if (!mRawHeap->initialized()) {
        LOGE("initRaw X failed: error initializing mRawHeap");
        mRawHeap = NULL;
        return false;
    }

    if (pict_count) {

        pict_count--;
        thumbnail_buf = hal_mmap(THUMBNAIL_BUFFER_SIZE,
                                 &pmemThumbnailfd);

        LOGV("do_mmap thumbnail pbuf = 0x%x, pmem_fd = %d\n",
            (unsigned int)thumbnail_buf, pmemThumbnailfd);

        if (thumbnail_buf == NULL) {
            LOGE("cannot allocate thumbnail memory");
            return false;
        }

        main_img_buf = (unsigned char *)mRawHeap->mHeap->base();
        pmemSnapshotfd = mRawHeap->mHeap->getHeapID();
        LOGV("do_mmap snapshot pbuf = 0x%x, pmem_fd = %d\n",
             (unsigned int)main_img_buf, pmemSnapshotfd);

        if (main_img_buf == NULL) {
            LOGE("cannot allocate main memory");
            return false;
        }

        native_register_snapshot_bufs(camerafd,
                                      dimension,
                                      pmemThumbnailfd,
                                      pmemSnapshotfd,
                                      thumbnail_buf,
                                      main_img_buf);
    }

    if (initJpegHeap) {
        LOGV("initRaw: initializing mJpegHeap.");
        mJpegHeap =
        new AshmemPool(mJpegMaxSize,
                       kJpegBufferCount,
                       0, // we do not know how big the picture wil be
                       0,
                       "jpeg");
        if (!mJpegHeap->initialized()) {
            LOGE("initRaw X failed: error initializing mJpegHeap.");
            mJpegHeap = NULL;
            mRawHeap = NULL;
            return false;
        }
    }

    LOGV("initRaw X success");
    return true;
}

void QualcommCameraHardware::release() {
    LOGV("release E");
    Mutex::Autolock l(&mLock);

    int cnt , rc;
    struct msm_ctrl_cmd ctrlCmd;

    Mutex::Autolock singletonLock(&singleton_lock);

    LOGV("Exiting the app\n");
    if(camera_running !=0)
    {
        ctrlCmd.timeout_ms = 50000;
        ctrlCmd.length = 0;
        ctrlCmd.value = NULL;
        ctrlCmd.type = (uint16_t)CAMERA_EXIT;
        ctrlCmd.resp_fd = camerafd;
        Mutex::Autolock l(&mCamfTimeout);
        if(!camf_timeout_flag) {
            if (ioctl(camerafd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd) < 0) {
                LOGE("ioctl with CAMERA_EXIT failed\n");
            }

            if (LINK_join_cam_conf_thread()) {
                LOGE("config_thread exit failure!\n");
            } else {
                LOGI("pthread_cancel succeeded on conf_thread\n");
            }
        }
    }

    if (!frame_count) {
        Mutex::Autolock l(&mCamfTimeout);
        if(!camf_timeout_flag) {
            LINK_camframe_terminate();

            if (pthread_join(frame_thread, NULL) != 0) {
                LOGE("frame_thread exit failure!\n");
            } else {
                LOGV("pthread_cancel succeeded on frame_thread\n");
            }

            for (cnt = 0; cnt < PREVIEW_FRAMES_NUM-1; ++cnt) {
                LOGV("unregisterPreviewBuf %d\n", cnt);
                native_unregister_preview_bufs(camerafd,
                    dimension,
                    frames[cnt].fd,
                    (unsigned char *)frames[cnt].buffer);
                LOGV("do_munmap preview buffer %d, fd=%d, prev_buf=0x%x,"\
                     "size=%d\n", cnt, frames[cnt].fd,
                     (unsigned int)frames[cnt].buffer,frame_size);
                LOGV("do_munmap done with return value %d\n", rc);
            }
            LOGV("unregisterPreviewBuf %d\n", cnt);
            native_unregister_preview_bufs(camerafd,
                                           dimension,
                                           lastframe.fd,
                                           (unsigned char *)lastframe.buffer);
            LOGV("do_munmap done with return value %d\n", rc);
        }
        mPreviewHeap = NULL;
        frame_count = 1;
    }
    {
        Mutex::Autolock l(&mCamfTimeout);
        if ((!camf_timeout_flag) &&  pmemThumbnailfd > 0
            && pmemSnapshotfd > 0 && !pict_count) {
            native_unregister_snapshot_bufs(camerafd,
                                            dimension,
                                            pmemThumbnailfd, pmemSnapshotfd,
                                            thumbnail_buf, main_img_buf);

            rc = hal_munmap(pmemThumbnailfd, thumbnail_buf,
                            THUMBNAIL_BUFFER_SIZE);
            LOGV("do_munmap thumbnail buffer return value: %d\n", rc);
            pict_count++;
        }
    }
    if(camera_running !=0) {
        free(dimension);
        close(camerafd);

#if DLOPEN_LIBMMCAMERA
        if (libqcamera) {
            unsigned ref = ::dlclose(libqcamera);
            LOGV("dlclose(libqcamera) refcount %d", ref);
        }

#endif
        camera_running = 0;
    }
    LOGV("release X");
}

QualcommCameraHardware::~QualcommCameraHardware() {
    LOGV("~QualcommCameraHardware E");
    singleton.clear();
    LOGV("~QualcommCameraHardware X");
}

sp<IMemoryHeap> QualcommCameraHardware::getRawHeap() const {
    LOGV("getRawHeap");
    return mRawHeap != NULL ? mRawHeap->mHeap : NULL;
}

sp<IMemoryHeap> QualcommCameraHardware::getPreviewHeap() const {
    LOGV("getPreviewHeap");
    return mPreviewHeap != NULL ? mPreviewHeap->mHeap : NULL;
}

sp<IMemoryHeap> QualcommCameraHardware::getPreviewHeapnew(int i) const {
    LOGV("getPreviewHeap");
    return mPreviewHeap != NULL ? mPreviewHeap->mHeapnew[i] : NULL;
}

status_t QualcommCameraHardware::startPreview(preview_callback cb,
                                              zoomUpScale_callback zcb,
                                              void* user)
{
    LOGV("startPreview E");
    Mutex::Autolock l(&mLock);
    {
        Mutex::Autolock cbLock(&mCallbackLock);
        mZoomUpScaleCallback = zcb;
        if (mPreviewstatus) {
            mPreviewCallback = cb;
            mPreviewCallbackCookie = user;
            return NO_ERROR;
        }
    }

    if (!initPreview()) {
        LOGE("startPreview X initPreview failed.  Not starting preview.");
        return UNKNOWN_ERROR;
    }

    {
        Mutex::Autolock cbLock(&mCallbackLock);
        mPreviewCallback = cb;
        mPreviewCallbackCookie = user;
        mPreviewstatus = TRUE;
        mCameraRunning = mParameters.getCameraEnabledVal();
    }

    if (!native_start_preview(camerafd)) {
        LOGE("main: start_preview failed!\n");
        return UNKNOWN_ERROR;

    }
    mCameraRunning = mParameters.getCameraEnabledVal();
    LOGV("Camera App is Running %d %s ",mCameraRunning,
         (mCameraRunning ? "Yes" : "No"));

    setSensorWBLighting(camerafd, mParameters.getWBLighting());
    setSensorPreviewEffect(camerafd, mParameters.getEffect());
    setISOValue(camerafd, mParameters.getISOValue());
    setAntiBanding(camerafd, mParameters.getAntiBanding());
    setAutoexposureValue(camerafd, mParameters.getAutoexposureValue());
    setLensshadingValue(camerafd, mParameters.getLensshadingValue());
    setLedflashValue(camerafd, mParameters.getLedflashValue());

    if (mZoomInitialised == FALSE)
        initZoom();

    doZoomIfRequired();

    // Initialize AF state to AF_NOTSTARTED
    mAfLock.lock();
    mAfState = AF_NOTSTARTED;
    mAfLock.unlock();

    //Reset the Gps Information
    exif_table_numEntries = 0;

    LOGV("startPreview X");
    return NO_ERROR;
}

void QualcommCameraHardware::doZoomIfRequired() {
    if(pZoom.maximum_value <= 0)
        return;

    mZoomValueCurr = mParameters.getZoomValue();
    LOGV("in doZoomIfRequired mZoomValueCurr = %d", mZoomValueCurr);
    if (mZoomValuePrev != mZoomValueCurr) {
        LOGV("in doZoomIfRequired curr=%d min=%d max=%d", mZoomValueCurr, pZoom.minimum_value, pZoom.maximum_value);
        if ((mZoomValueCurr  <= pZoom.maximum_value) &&
         (mZoomValueCurr  >= pZoom.minimum_value) ) {
            pZoom.current_value = mZoomValueCurr;
            native_set_zoom(camerafd, (void *)&pZoom.current_value);
            mZoomValuePrev = mZoomValueCurr;
        }
    }
}

void QualcommCameraHardware::stopPreviewInternal()
{
    LOGV("stopPreviewInternal E");

    int cnt , rc;

    // Cancel auto focus.
    if (mAutoFocusCallback) {
        {
            Mutex::Autolock cbLock(&mCallbackLock);
            mAutoFocusCallback = NULL;
            mAutoFocusCallbackCookie = NULL;
        }
        cancelAutoFocus();
    }

    {
        Mutex::Autolock cbLock(&mCallbackLock);
        mPreviewCallback = NULL;
        mZoomUpScaleCallback = NULL;
        mPreviewCallbackCookie = NULL;
        mCameraRunning = 0;
        if(mRecordingCallback != NULL)
            return;
        if(!mPreviewstatus)
            return;
        mPreviewstatus = NULL;
        mZoomInitialised = FALSE;
    }
    {
        Mutex::Autolock l(&mCamfTimeout);
        if(!camf_timeout_flag) {
            native_stop_preview(camerafd);

            if (!frame_count) {
                LINK_camframe_terminate();
                if (pthread_join(frame_thread, NULL) != 0) {
                    LOGE("frame_thread exit failure!\n");
                } else {
                    LOGV("pthread_cancel succeeded on frame_thread\n");
                }

                for (cnt = 0; cnt < PREVIEW_FRAMES_NUM-1; ++cnt) {
                    native_unregister_preview_bufs(camerafd,
                        dimension,frames[cnt].fd,
                        (unsigned char *)frames[cnt].buffer);
                }
                native_unregister_preview_bufs(camerafd, dimension,
                lastframe.fd,(unsigned char *)lastframe.buffer);
                frame_count = 1;
            }
        }
    }

    LOGV("stopPreviewInternal: Freeing preview heap.");
    if (mReusePreviewBuffers == 0)
	{
       mPreviewHeap = NULL;
    }
    mPreviewCallback = NULL;
    prevWidth = 0;

    LOGV("stopPreviewInternal: X Preview has stopped.");
}

void QualcommCameraHardware::stopPreview() {
    LOGV("stopPreview: E");
    Mutex::Autolock l(&mLock);
    {
        mReusePreviewBuffers = 0;
        Mutex::Autolock lock(&mStateLock);
        LOGV("WAIT FOR QCS IDLE IN STOP PREVIEW");
        while(mCameraState != QCS_IDLE)
        mStateWait.wait(mStateLock);
    }
    stopPreviewInternal();
    LOGV("stopPreview: X");
}

void QualcommCameraHardware::runAutoFocus()
{
    mAutoFocusThreadLock.lock();

#if DLOPEN_LIBMMCAMERA
    // We need to maintain a reference to libqcamera.so for the duration of the
    // AF thread, because we do not know when it will exit relative to the
    // lifetime of this object.  We do not want to dlclose() libqcamera while
    // LINK_cam_frame is still running.
    void *libhandle = ::dlopen("libqcamera.so", RTLD_NOW);
    LOGV("AF: loading libqcamera at %p", libhandle);
    if (!libhandle) {
        LOGE("FATAL ERROR: could not dlopen libqcamera.so: %s", dlerror());
        mAutoFocusThreadRunning = false;
        mAutoFocusThreadLock.unlock();
        // If dlopen fails we change the camera state back to IDLE .Else if
        // camera is exitted it will wait forever for state to become idle.
        {
            Mutex::Autolock lock(&mStateLock);
            mCameraState = QCS_IDLE;
            mStateWait.broadcast();
        }
        return;
    }
#endif
    isp3a_af_mode_t afModeValue = AF_MODE_AUTO;
    const char *focus_value = mParameters.getAutoFocusValue();
    for (int i = 0; i < MAX_AUTOFOCUS_VALUES; i++) {
        if (! strcmp(autofocusvalues[i], focus_value)) {
            LOGE("setAutoFocusValue : Setting AF Mode : %s Index : %d ", autofocusvalues[i], i);
            afModeValue = (isp3a_af_mode_t) i;
            break;
        }
    }

    /* This will block until either AF completes or is cancelled. */
    LOGV("af start (fd %d)", camerafd);

    status_t err;
    bool status = FALSE;
    err = mAfLock.tryLock();
    if(err == NO_ERROR) {
        //Got Lock, so start AF if required.
        if(mAfState != AF_CANCELLED) {
            mAfState = AF_STARTED;
            LOGV("Start AF");
            status = native_set_afmode(camerafd, afModeValue);
        }
        mAfLock.unlock();
    }
    else {
        //AF Cancel would have acquired the lock,
        //so, no need to perform any AF
        LOGV("Failed to obtain Lock...is busy");
        status = FALSE;
    }

    LOGV("af done: %d", (int)status);
    mAutoFocusThreadRunning = false;
    mAutoFocusThreadLock.unlock();

    mCallbackLock.lock();
    autofocus_callback cb = mAutoFocusCallback;
    void *data = mAutoFocusCallbackCookie;
    mCallbackLock.unlock();
    if (cb != NULL)
        cb(status, data);

    mCallbackLock.lock();
    mAutoFocusCallback = NULL;
    mAutoFocusCallbackCookie = NULL;
    mCallbackLock.unlock();

#if DLOPEN_LIBMMCAMERA
    if (libhandle) {
        ::dlclose(libhandle);
        LOGV("AF: dlclose(libqcamera)");
    }
#endif
    {
        Mutex::Autolock lock(&mStateLock);
        LOGV(" LOCK ACQUIRED in autofocus");
        mCameraState = QCS_IDLE;
        mStateWait.broadcast();
        LOGV(" SIGNALLED QCS_IDLE in autofocus");
    }

}

void QualcommCameraHardware::cancelAutoFocus()
{
    LOGV("cancelAutoFocus E");
    status_t err;
    err = mAfLock.tryLock();
    if(err == NO_ERROR) {
        //Got Lock, means either AF hasn't started or
        // AF is done. So no need to cancel it, just change the state
        LOGV("Change AF State to Cancelled");
        mAfState = AF_CANCELLED;
        mAfLock.unlock();
    }
    else {
        //AF is in Progess, So cancel it
        LOGV("Lock busy...cancel AF");
        native_cancel_afmode(camerafd);
    }
    LOGV("cancelAutoFocus X");
}

void *auto_focus_thread(void *user)
{
    LOGV("auto_focus_thread E");
    sp<QualcommCameraHardware> obj = QualcommCameraHardware::getInstance();
    if (obj != 0) {
        obj->runAutoFocus();
    }
    else LOGW("not starting autofocus: the object went away!");
    LOGV("auto_focus_thread X");
    return NULL;
}

status_t QualcommCameraHardware::autoFocus(autofocus_callback af_cb,
                                           void *user)
{
    LOGV("autoFocus E");
    Mutex::Autolock l(&mLock);
    if( afSupport[sensor_type] == FALSE )
    {
        bool status = TRUE;
        LOGE("Auto Focus is not supported for this Sensor (%d)", sensor_type);
        if (af_cb != NULL)
            af_cb(status, user);
        mCallbackLock.lock();
        mAutoFocusCallback = NULL;
        mAutoFocusCallbackCookie = NULL;
        mCallbackLock.unlock();
        LOGV("autoFocus X");
        return NO_ERROR;
    }

    print_time();
    if (camerafd < 0) {
        LOGE("not starting autofocus: main control fd %d", camerafd);
        return UNKNOWN_ERROR;
    }

    if (mAutoFocusCallback != NULL) {
        LOGW("Auto focus is already in progress");
        return mAutoFocusCallback == af_cb ? NO_ERROR : INVALID_OPERATION;
    }
    LOGV("Start autofocus operation\n");
    {
        Mutex::Autolock lock(&mStateLock);
        while(mCameraState != QCS_IDLE) {
            LOGV("Start autofocus wait if previous picture operation is not complete\n");
            mStateWait.wait(mStateLock);
        }
        //The below state variable QCS_PREVIEW_IN_PROGRESS is to indicate when the autofocus is in
        //progress
        mCameraState = QCS_PREVIEW_IN_PROGRESS;
    }
    {
        Mutex::Autolock cbl(&mCallbackLock);
        mAutoFocusCallback = af_cb;
        mAutoFocusCallbackCookie = user;
    }

    {
        mAutoFocusThreadLock.lock();
        if (!mAutoFocusThreadRunning) {
            /*The decoupling of LED flash and Auto Focus needs a
            new command CAMERA_PREPARE_SNAPSHOT.*/
            if (native_prepare_snapshot(camerafd) == FALSE) {
               LOGE("main:%d native_prepare_snapshot failed!\n", __LINE__);
               mAutoFocusThreadLock.unlock();
               mCameraState = QCS_IDLE;
               return UNKNOWN_ERROR;
            }

            // Create a detatched thread here so that we don't have to wait
            // for it when we cancel AF.
            pthread_t thr;
            pthread_attr_t attr;
            pthread_attr_init(&attr);
            pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
            mAutoFocusThreadRunning =
                !pthread_create(&thr, &attr,
                                auto_focus_thread, NULL);
            if (!mAutoFocusThreadRunning) {
                LOGE("failed to start autofocus thread");
                mAutoFocusThreadLock.unlock();
                mCameraState = QCS_IDLE;
                return UNKNOWN_ERROR;
            }
        }
        mAutoFocusThreadLock.unlock();
    }

    LOGV("autoFocus X");
    return NO_ERROR;
}

static rat_t latitude[3];
static rat_t longitude[3];
static char lonref[2];
static char latref[2];
static char dateTime[20];
static rat_t altitude;

static void addExifTag(exif_tag_id_t tagid, exif_tag_type_t type,
                        uint32_t count, uint8_t copy, void *data) {

    if(exif_table_numEntries == MAX_EXIF_TABLE_ENTRIES) {
        LOGE("Number of entries exceeded limit");
        return;
    }

    int index = exif_table_numEntries;
    exif_data[index].tag_id = tagid;
	exif_data[index].tag_entry.type = type;
	exif_data[index].tag_entry.count = count;
	exif_data[index].tag_entry.copy = copy;
    if((type == EXIF_RATIONAL) && (count > 1))
        exif_data[index].tag_entry.data._rats = (rat_t *)data;
    if((type == EXIF_RATIONAL) && (count == 1))
        exif_data[index].tag_entry.data._rat = *(rat_t *)data;
    else if(type == EXIF_ASCII)
        exif_data[index].tag_entry.data._ascii = (char *)data;
    else if(type == EXIF_BYTE)
        exif_data[index].tag_entry.data._byte = *(uint8_t *)data;

    // Increase number of entries
    exif_table_numEntries++;
}

static void parseLatLong(const char *latlonString, int *pDegrees,
                           int *pMinutes, int *pSeconds ) {

    double value = atof(latlonString);
    value = fabs(value);
    int degrees = (int) value;

    double remainder = value - degrees;
    int minutes = (int) (remainder * 60);
    int seconds = (int) (((remainder * 60) - minutes) * 60 * 1000);

    *pDegrees = degrees;
    *pMinutes = minutes;
    *pSeconds = seconds;
}

static void setLatLon(exif_tag_id_t tag, const char *latlonString) {

    int degrees, minutes, seconds;

    parseLatLong(latlonString, &degrees, &minutes, &seconds);

    rat_t value[3] = { {degrees, 1},
                       {minutes, 1},
                       {seconds, 1000} };

    if(tag == EXIFTAGID_GPS_LATITUDE) {
        memcpy(latitude, value, sizeof(latitude));
        addExifTag(EXIFTAGID_GPS_LATITUDE, EXIF_RATIONAL, 3,
                    1, (void *)latitude);
    } else {
        memcpy(longitude, value, sizeof(longitude));
        addExifTag(EXIFTAGID_GPS_LONGITUDE, EXIF_RATIONAL, 3,
                    1, (void *)longitude);
    }
}

void QualcommCameraHardware::setGpsParameters() {
    const char *str = NULL;

    //Set Latitude
    str = mParameters.getLatitude();
    if(str != NULL) {
        setLatLon(EXIFTAGID_GPS_LATITUDE, str);
        //set Latitude Ref
        str = NULL;
        str = mParameters.getLatitudeRef();
        if(str != NULL) {
            strncpy(latref, str, 1);
            latref[1] = '\0';
            addExifTag(EXIFTAGID_GPS_LATITUDE_REF, EXIF_ASCII, 2,
                        1, (void *)latref);
        }
    }

    //set Longitude
    str = NULL;
    str = mParameters.getLongitude();
    if(str != NULL) {
        setLatLon(EXIFTAGID_GPS_LONGITUDE, str);
        //set Longitude Ref
        str = NULL;
        str = mParameters.getLongitudeRef();
        if(str != NULL) {
            strncpy(lonref, str, 1);
            lonref[1] = '\0';
            addExifTag(EXIFTAGID_GPS_LONGITUDE_REF, EXIF_ASCII, 2,
                        1, (void *)lonref);
	}
    }

    //set Altitude
    str = NULL;
    str = mParameters.getAltitude();
    if(str != NULL) {
        int value = atoi(str);
        rat_t alt_value = {value, 1000};
        memcpy(&altitude, &alt_value, sizeof(altitude));
        addExifTag(EXIFTAGID_GPS_ALTITUDE, EXIF_RATIONAL, 1,
                    1, (void *)&altitude);
        //set AltitudeRef
        int ref = mParameters.getAltitudeRef();
        if( !(ref < 0 || ref > 1) )
            addExifTag(EXIFTAGID_GPS_ALTITUDE_REF, EXIF_BYTE, 1,
                        1, (void *)&ref);
    }

}


status_t QualcommCameraHardware::takePicture(shutter_callback shutter_cb,
                                             raw_callback raw_cb,
                                             jpeg_callback jpeg_cb,
                                             void* user)
{
    LOGV("takePicture: E raw_cb = %p, jpeg_cb = %p",
         raw_cb, jpeg_cb);
    Mutex::Autolock l(&mLock);
    unsigned char  rc ;
    mReusePreviewBuffers = 1;
    print_time();
    char request = (!strcmp(mParameters.getPictureFormat(),"jpeg"))
                   ? POST_TAKE_PICTURE : POST_TAKE_RAW_SNAPSHOT;

    {
        Mutex::Autolock lock(&mStateLock);
        while(mCameraState != QCS_IDLE)
        mStateWait.wait(mStateLock);
        mCameraState = QCS_WAITING_RAW;
    }

    if(request == POST_TAKE_PICTURE) {
        if (native_prepare_snapshot(camerafd) == FALSE) {
            LOGE("main:%d native_prepare_snapshot failed!\n", __LINE__);
            return UNKNOWN_ERROR;
        }
    }

    stopPreviewInternal();

    if(mParameters.getRecordLocation() == 1)
        setGpsParameters();

    //set TimeStamp
    const char *str = NULL;
    str = NULL;
    str = mParameters.getDateTime();
    if(str != NULL) {
        strncpy(dateTime, str, 19);
        dateTime[19] = '\0';
        addExifTag(EXIFTAGID_EXIF_DATE_TIME_ORIGINAL, EXIF_ASCII,
                    20, 1, (void *)dateTime);
    }

    if(request == POST_TAKE_PICTURE) {
        if (!initRaw(jpeg_cb!=NULL)) {
            LOGE("initRaw failed.  Not taking picture.");
            return UNKNOWN_ERROR;
        }
    } else {
        if(!initRawSnapshot()) {
            LOGE ("initRawSnapshot failed. Not taking Raw Snapshot");
            return UNKNOWN_ERROR;
        }
    }

    {
        Mutex::Autolock cbLock(&mCallbackLock);
        LOGE("TAKE PICTURE LOCK ACQUIRED");
        mShutterCallback = shutter_cb;
        mRawPictureCallback = raw_cb;
        mJpegPictureCallback = jpeg_cb;
        mPictureCallbackCookie = user;
    }

    if(request == POST_TAKE_PICTURE) {
        if (native_start_snapshot(camerafd) == FALSE) {
            LOGE("main:%d start_preview failed!\n", __LINE__);
            return UNKNOWN_ERROR;
        }
    } else {
        if(native_start_raw_snapshot(camerafd)== FALSE) {
            LOGE("native start raw snapshot failed ");
            return UNKNOWN_ERROR;
        }
    }

    write(handler_request[1],&request,1);

    LOGV("takePicture: X");
    print_time();

    if(!rc) {
        LOGE("Take Picture operation failed.");
    }
    return NO_ERROR;
}

status_t QualcommCameraHardware::cancelPicture(bool cancel_shutter,
                                               bool cancel_raw,
                                               bool cancel_jpeg)
{
    LOGV("cancelPicture: E cancel_shutter = %d, cancel_raw = %d," \
         "cancel_jpeg = %d", cancel_shutter, cancel_raw, cancel_jpeg);

    char request = POST_CANCEL_PICTURE;

    Mutex::Autolock l(&mLock);
    {
        Mutex::Autolock cbLock(&mCallbackLock);
        if (cancel_shutter) mShutterCallback = NULL;
        if (cancel_raw) mRawPictureCallback = NULL;
        if (cancel_jpeg) mJpegPictureCallback = NULL;
    }

    {
        Mutex::Autolock lock(&mStateLock);
        while(mCameraState != QCS_IDLE)
            mStateWait.wait(mStateLock);
    }
    if(camera_running!=0) {
        write(handler_request[1],&request,1);

        if(pthread_join(handler_thread,NULL)!=0) {
            LOGV("picture handler thread termination failed");
        } else {
            LOGV("picture handler thread termination passed");
        }

        close(handler_request[1]);
    }
    LOGV("cancelPicture: X");
    return NO_ERROR;
}

status_t QualcommCameraHardware::setParameters(const CameraParameters& params){
    LOGV("setParameters: E params = %p", &params);
    Mutex::Autolock l(&mLock);
    int width, height;

    mParameters = params;
    params.getPreviewSize(&width, &height);
    LOGV("requested size %d x %d", width, height);
    preview_size_type* ps = preview_sizes;
    size_t i;
    for (i = 0; i < PREVIEW_SIZE_COUNT; ++i, ++ps) {
        if (width >= ps->width && height >= ps->height) break;
    }
    if (i == PREVIEW_SIZE_COUNT)
        ps--;

    LOGV("actual size %d x %d", ps->width, ps->height);
    mParameters.setPreviewSize(ps->width, ps->height);

    dimension->display_width       = ps->width;
    dimension->display_height      = ps->height;

    mParameters.getPreviewSize(&mPreviewWidth, &mPreviewHeight);
    mParameters.getPictureSize(&mRawWidth, &mRawHeight);

    mPreviewWidth = (mPreviewWidth + 1) & ~1;
    mPreviewHeight = (mPreviewHeight + 1) & ~1;
    mRawHeight = (mRawHeight + 1) & ~1;
    mRawWidth = (mRawWidth + 1) & ~1;

    mCameraRunning = mParameters.getCameraEnabledVal();
    LOGV("Camera App is Running %d %s ",mCameraRunning,
         (mCameraRunning ? "Yes" : "No"));

    if (mCameraRunning == 1) {
        if (mbrightness !=  mParameters.getBrightness()) {
            LOGV(" new brightness value : %d ", mParameters.getBrightness());
            mbrightness =  mParameters.getBrightness();
            setBrightness(mbrightness);
        }

        // Init Zoom parameters, first time
        if (mZoomInitialised == FALSE)
            initZoom();

        doZoomIfRequired();
    }
    LOGV("setParameters: X ");
    return NO_ERROR ;
}

CameraParameters QualcommCameraHardware::getParameters() const {
    LOGV("getParameters: EX");
    return mParameters;
    }

extern "C" sp<CameraHardwareInterface> openCameraHardware() {
    LOGV("openCameraHardware: call createInstance");
    return QualcommCameraHardware::createInstance();
}

wp<QualcommCameraHardware> QualcommCameraHardware::singleton;

// If the hardware already exists, return a strong pointer to the current
// object. If not, create a new hardware object, put it in the singleton,
// and return it.
sp<CameraHardwareInterface> QualcommCameraHardware::createInstance() {
    bool retVal = TRUE;
    LOGV("createInstance: E");

    Mutex::Autolock lock(&singleton_lock);
    if (singleton != 0) {
        sp<CameraHardwareInterface> hardware = singleton.promote();
        if (hardware != 0) {
            LOGV("createInstance: X return existing hardware=%p",
                 &(*hardware));
            return hardware;
        }
    }
    QualcommCameraHardware *cam = new QualcommCameraHardware();
    sp<QualcommCameraHardware> hardware(cam);
    singleton = hardware;

    cam->initDefaultParameters();

    retVal = cam->startCameraIfNecessary();
    if(retVal == TRUE) {
        LOGV("createInstance: X created hardware=%p", &(*hardware));
        return hardware;
    } else {
        singleton.clear();
        return NULL;
    }
}

// For internal use only, hence the strong pointer to the derived type.
sp<QualcommCameraHardware> QualcommCameraHardware::getInstance() {
    sp<CameraHardwareInterface> hardware = singleton.promote();
    if (hardware != 0) {
        //LOGV("getInstance: X old instance of hardware");
        return sp<QualcommCameraHardware>
               (static_cast<QualcommCameraHardware*>(hardware.get()));
    } else {
        LOGV("getInstance: X new instance of hardware");
        return sp<QualcommCameraHardware>();
    }
}

static void dump_to_file(const char *fname,
                         uint8_t *buf, uint32_t size)
{
    int nw, cnt = 0;
    uint32_t written = 0;

    LOGD("opening file [%s]\n", fname);
    int fd = open(fname, O_RDWR | O_CREAT);
    if (fd < 0) {
        LOGE("failed to create file [%s]: %s", fname, strerror(errno));
        return;
    }

    LOGD("writing %d bytes to file [%s]\n", size, fname);
    while (written < size) {
        nw = ::write(fd,
             buf + written,
             size - written);
        if (nw < 0) {
            LOGE("failed to write to file [%s]: %s",
                 fname, strerror(errno));
            break;
        }
        written += nw;
        cnt++;
    }
    LOGD("done writing %d bytes to file [%s] in %d passes\n",
         size, fname, cnt);
    ::close(fd);
}

static ssize_t previewframe_offset = 0;
static int dcount = 0;
void QualcommCameraHardware::receivePreviewFrame(struct msm_frame *frame) {
    Mutex::Autolock cbLock(&mCallbackLock);

    if (mPreviewCallback == NULL)
        return;

    if ((unsigned int)mPreviewHeap->mHeapnew[previewframe_offset]->base() !=
        (unsigned int)frame->buffer)
    {
        for (previewframe_offset = 0; previewframe_offset < 4;
             previewframe_offset++)
        {
            if((unsigned int)
                mPreviewHeap->mHeapnew[previewframe_offset]->base() ==
                (unsigned int)frame->buffer)
            break;
        }
	 }
    common_crop_t *crop = (common_crop_t *) (frame->cropinfo);


    // MDP Scaling required for zoom, pass the crop rect to Camera Services
    if( crop->update_flag && crop->out1_w > 0 && crop->in1_w > 0 && prevWidth != crop->in1_w ) {

        // calculate crop rectangle
        copybit_rect_t crop_rect;
        crop_rect.l = (crop->out1_w - crop->in1_w) / 2;
        crop_rect.r = crop_rect.l + crop->in1_w;
        crop_rect.t = (crop->out1_h - crop->in1_h)/2;
        crop_rect.b = crop_rect.t + crop->in1_h;
        LOGV("in1_w = %d   in1_h = %d", crop->in1_w, crop->in1_h);
        LOGV("out1_w = %d  out1_h = %d", crop->out1_w, crop->out1_h);
        LOGV("in2_w = %d   in2_h = %d", crop->in2_w, crop->in2_h);
        LOGV("out2_w = %d  out2_h = %d", crop->out2_w, crop->out2_h);
        // call zoom scale params update callback
        status_t zoom_upscale_result = UNKNOWN_ERROR;
        if(mZoomUpScaleCallback)
        {
            LOGV("calling mZoomUpScaleCallback ");
            mZoomUpScaleCallback(&crop_rect, mPreviewCallbackCookie, &zoom_upscale_result);
            LOGV("zoom_upscale_result = %d", zoom_upscale_result);
        }
        else
            LOGV(" mZoomUpScaleCallback null");

        if(zoom_upscale_result == NO_ERROR)
            prevWidth = crop->in1_w;

    }
    if (mPreviewCallback != NULL) {
        mPreviewCallback(mPreviewHeap->mBuffers[previewframe_offset],
            previewframe_offset, mPreviewCallbackCookie);
    }

    if (mRecordingCallback != NULL) {
        mReleaseRecordingFrame = FALSE;
        mRecordingCallback(systemTime(),
            mPreviewHeap->mBuffers[previewframe_offset],
            mRecordingCallbackCookie);
    }
    previewframe_offset--;
    previewframe_offset &= 3;

    if (mRecordingCallback != NULL) {
        while (mReleaseRecordingFrame!=TRUE) {
        LOGV("block for release frame request/command");
        mRecordWait.wait(mCallbackLock);
        }
    }
}

status_t QualcommCameraHardware::startRecording(
    recording_callback rcb, void *ruser)
{
    LOGV("start Recording E");
    Mutex::Autolock l(&mLock);
    {
        Mutex::Autolock cbLock(&mCallbackLock);
        if (mPreviewstatus) {
            mRecordingCallback = rcb;
            mRecordingCallbackCookie = ruser;
            return NO_ERROR;
        }
    }

    if (!initPreview()) {
        LOGE("startPreview X initPreview failed.  Not starting preview.");
        return UNKNOWN_ERROR;
    }

    {
        Mutex::Autolock cbLock(&mCallbackLock);
        mRecordingCallback = rcb;
        mRecordingCallbackCookie = ruser;
        mPreviewstatus = TRUE;
        mCameraRunning = mParameters.getCameraEnabledVal();
    }

    if (!native_start_preview(camerafd)) {
        LOGE("main: start_preview failed!\n");
        return UNKNOWN_ERROR;

    }
    LOGV("Start Recording X");
    return NO_ERROR;
}

void QualcommCameraHardware::stopRecording() {
    LOGV("stopRecording: E");
    Mutex::Autolock l(&mLock);
    int cnt = 0;
    {
        Mutex::Autolock cbLock(&mCallbackLock);
        mRecordingCallback = NULL;
        mRecordingCallbackCookie = NULL;
        mReleaseRecordingFrame = TRUE;
        mRecordWait.signal();
        mCameraRunning = 0;
        if(mPreviewCallback != NULL)
            return;
        mPreviewstatus = NULL;
    }
    native_stop_preview(camerafd);

    LOGV("stopRecording: Freeing preview heap.");
    if (!frame_count) {
        LINK_camframe_terminate();
        for (cnt = 0; cnt < PREVIEW_FRAMES_NUM-1; ++cnt) {
            native_unregister_preview_bufs(camerafd,
                dimension,frames[cnt].fd, (unsigned char *)frames[cnt].buffer);
        }
        native_unregister_preview_bufs(camerafd, dimension,lastframe.fd,
                                       (unsigned char *)lastframe.buffer);
        frame_count = 1;
    }
    mPreviewHeap = NULL;
    mRecordingCallback = NULL;
    LOGV("stopRecording: X");
}

void QualcommCameraHardware::releaseRecordingFrame(
        const sp<IMemory>& mem __attribute__((unused)))
{
    LOGV("Release Recording Frame E");
    Mutex::Autolock l(&mLock);
    LOGV("Release Recording Frame mlock acquired");
    Mutex::Autolock rLock(&mCallbackLock);
    LOGV("Release Recording Frame callback lock");
    mReleaseRecordingFrame = TRUE;
    mRecordWait.signal();
    LOGV("Release Recording Frame X");
}

bool QualcommCameraHardware::recordingEnabled() {
    Mutex::Autolock l(&mLock);
    return (mPreviewCallback != NULL && mRecordingCallback != NULL);
}

void QualcommCameraHardware::notifyShutter() {
    LOGV("notifyShutter: E");
    print_time();
    if (mShutterCallback)
        mShutterCallback(mPictureCallbackCookie);
    print_time();
    LOGV("notifyShutter: X");
}

static ssize_t snapshot_offset = 0;

unsigned char  QualcommCameraHardware::receiveRawSnapshot() {
    LOGV("receiveRawSnapshot: E");

    unsigned char errorvalue = FALSE;
    unsigned char ret = FALSE;
    unsigned char rete = TRUE;

    notifyShutter();
    if (mRawPictureCallback != NULL) {
        if(( ret=native_get_picture(camerafd, &cropInfo))== FALSE) {
            LOGE("main:%d getPicture failed!\n", __LINE__);
            rete = FALSE;
        } else {
#ifdef DUMP_RAW_SNAPSHOT
            dump_to_file("data/rawsnapshot.raw",
                         (uint8_t *)main_img_buf , mRawSnapshotSize );
#endif
            // Create a Ashmemm heap and copy rawimage to ashmem
            // to send it to camera app
            mRawSnapshotHeap = NULL;
            mRawSnapshotHeap = new AshmemPool(mRawSnapshotSize,
                                              1,
                                              mRawSnapshotSize,
                                              0,
                                              "rawsnapshot");

            if (!mRawSnapshotHeap->initialized()) {
                LOGE("mRawHeap initialization X failed: "\
                      "error initializing mRawHeap.");
                mRawSnapshotHeap = NULL;
                rete = FALSE;
            } else {
                memcpy(mRawSnapshotHeap->mHeap->base(), main_img_buf,
                       mRawSnapshotSize);
                if(mJpegPictureCallback) {
                    mJpegPictureCallback(mRawSnapshotHeap->mBuffers[0],
                                         mPictureCallbackCookie);
                } else {
                    rete = FALSE;
                }
                usleep(200*1000);
            }
        }
    } else {
        rete = FALSE;
    }

    native_unregister_raw_snapshot_bufs(camerafd,
                                        dimension,
                                        pmemSnapshotfd,
                                        main_img_buf);
    mRawSnapshotHeap = NULL;
    int rc = hal_munmap(pmemSnapshotfd, main_img_buf,
                        mRawSnapshotSize);

    {
        Mutex::Autolock lock(&mStateLock);
        LOGE(" LOCK ACQUIRED in receive RawsnapShot\n");
        mCameraState = QCS_IDLE;
        mStateWait.broadcast();
        LOGE(" SIGNALLED QCS_IDLE in receiveRawSnapShot\n");
    }


    LOGV("hal_munmap raw snapshot buffer return value: %d\n", rc);
    LOGE("receiveRawSnapshot: X");
    return rete;
}

unsigned char  QualcommCameraHardware::receiveRawPicture() {
    LOGV("receiveRawPicture: E");
    print_time();

    unsigned char errorvalue = FALSE;
    unsigned char ret = FALSE;
    unsigned char rete = TRUE;

    prevWidth = 0;

 // Mutex::Autolock cbLock(&mCallbackLock);
    int rc;
    notifyShutter();
    if (mRawPictureCallback != NULL) {
        if(( ret=native_get_picture(camerafd, &cropInfo))== FALSE) {
            LOGE("main:%d getPicture failed!\n", __LINE__);
            rete = FALSE;
        } else {
            ssize_t offset = (mRawWidth * mRawHeight  * 1.5
                              * snapshot_offset);

#if CAPTURE_RAW
            dump_to_file("data/photo_qc.raw",
                         (uint8_t *)main_img_buf , mRawWidth *
                         mRawHeight * 1.5 );
#endif

        LOGV("I am in receivesnapshot frames%d",(int)snapshot_offset);

        mRawPictureCallback(mRawHeap->mBuffers[offset],
                            mPictureCallbackCookie);
        }
    } else {
        LOGE("Raw-picture callback was canceled--skipping.");
        ret = FALSE;
        rete = FALSE;
    }

    // PASS THE RAW IMAGE TO JPEG ENCODE ENGINE
    if (mJpegPictureCallback != NULL && ret) {
        mJpegSize = 0;
        if (!LINK_jpeg_encoder_init()) {
            LOGE("jpeg_encoding_init failed.\n");
            rete = FALSE;
            ret = FALSE;
        }
        LOGV("Thumbnail Input dimensions : in1_w = %d in1_h = %d ", cropInfo_s.in1_w, cropInfo_s.in1_h);
        LOGV("Thumbnail Output dimensions : out1_w = %d out1_h = %d ", cropInfo_s.out1_w, cropInfo_s.out1_h);
        LOGV("Snapshot Input dimensions : in2_w = %d in2_h = %d", cropInfo_s.in2_w, cropInfo_s.in2_h);
        LOGV("Snapshot Output dimensions : out2_w = %d out2_h = %d ", cropInfo_s.out2_w, cropInfo_s.out2_h);
        errorvalue = native_jpeg_encode(dimension, pmemThumbnailfd,
                                        pmemSnapshotfd,thumbnail_buf,
                                        main_img_buf, &cropInfo_s);
        if (!errorvalue) {
            LOGE("jpeg encoding failed\n");
            rete = FALSE;
        }
    }

    if ((mJpegPictureCallback == NULL) || !errorvalue ||
         !ret || (mRawPictureCallback == NULL)) {
        LOGE("JPEG callback was cancelled--not encoding image.");
        // We need to keep the raw heap around until the JPEG is fully
        // encoded, because the JPEG encode uses the raw image contained in
        // that heap.
        LINK_jpeg_encoder_join();
        if (pmemThumbnailfd > 0 && pmemSnapshotfd > 0 && !pict_count) {
            native_unregister_snapshot_bufs(camerafd,
                                            dimension,
                                            pmemThumbnailfd, pmemSnapshotfd,
                                            thumbnail_buf, main_img_buf);

            rc = hal_munmap(pmemThumbnailfd, thumbnail_buf,
                            THUMBNAIL_BUFFER_SIZE);
            LOGV("do_munmap thumbnail buffer return value: %d\n", rc);
            pict_count++;
        }
        mRawHeap = NULL;
        {
            Mutex::Autolock lock(&mStateLock);
            LOGE(" LOCK ACQUIRED in receive jpegpicture");
            mCameraState = QCS_IDLE;
            mStateWait.signal();
            LOGE(" SIGNALLED QCS_IDLE in receivejpegpicture");
        }
    }
    else {
       {
           LOGV("receiveRawPicture begin wait for jpeg to complete: E");
           Mutex::Autolock lock(&mStateLock);
           LOGV("receiveRawPicture lock acquired wait for jpeg : E");
           while(mCameraState != QCS_WAITING_JPEG)
               mStateWait.wait(mStateLock);
       }
    }
    LOGV("receiveRawPicture lock released wait for jpeg done: E");
    LINK_jpeg_encoder_join();
    LOGV("receiveRawPicture jpeg encoder join done: E");
    {
        Mutex::Autolock lock(&mStateLock);
        LOGV(" LOCK ACQUIRED in receive rawpicture to signal");
        mCameraState = QCS_IDLE;
        mStateWait.signal();
        LOGE(" SIGNALLED QCS_IDLE in receiverawpicture");
    }
    print_time();
    LOGE("receiveRawPicture: X");
    return rete;
}

void QualcommCameraHardware::receiveJpegPictureFragment(uint8_t * buff_ptr,
                                                        uint32_t buff_size)
{
    uint32_t remaining = mJpegHeap->mHeap->virtualSize();
    remaining -= mJpegSize;
    uint8_t * base = (uint8_t *)mJpegHeap->mHeap->base();

    LOGV("receiveJpegPictureFragment");

    if (buff_size > remaining) {
        LOGE("receiveJpegPictureFragment: size %d exceeds what "
             "remains in JPEG heap (%d), truncating",
             buff_size, remaining);
        buff_size = remaining;
    }
    memcpy(base + mJpegSize, buff_ptr, buff_size);
    mJpegSize += buff_size;
}

void QualcommCameraHardware::receiveJpegPicture(void) {
    LOGV("receiveJpegPicture: E image (%d bytes out of %d)",
          mJpegSize, mJpegHeap->mBufferSize);
    print_time();
    Mutex::Autolock cbLock(&mCallbackLock);

    int index = 0,rc;
    if (mJpegPictureCallback) {
        // The reason we do not allocate into mJpegHeap->mBuffers[offset] is
        // that the JPEG image's size will probably change from one snapshot
        // to the next, so we cannot reuse the MemoryBase object.
        sp<MemoryBase> buffer = new MemoryBase(mJpegHeap->mHeap,
                                    index * mJpegHeap->mBufferSize +
                                    mJpegHeap->mFrameOffset, mJpegSize);

        mJpegPictureCallback(buffer, mPictureCallbackCookie);
        buffer = NULL;
    } else {
        LOGV("JPEG callback was cancelled--not delivering image.");
    }
    // NOTE: the JPEG encoder uses the raw image contained in mRawHeap, so we
    // need to keep the heap around until the encoding is complete.
    mJpegHeap = NULL;

    if (pmemThumbnailfd > 0 && pmemSnapshotfd > 0 && !pict_count) {
        native_unregister_snapshot_bufs(camerafd,
                                        dimension,
                                        pmemThumbnailfd, pmemSnapshotfd,
                                        thumbnail_buf, main_img_buf);

        rc = hal_munmap(pmemThumbnailfd, thumbnail_buf,
                        THUMBNAIL_BUFFER_SIZE);
        LOGV("do_munmap thumbnail buffer return value: %d\n", rc);

        pict_count++;
    }
    mRawHeap = NULL;
    {
        Mutex::Autolock lock(&mStateLock);
        LOGV(" LOCK ACQUIRED in receive jpegpicture");
        mCameraState = QCS_WAITING_JPEG;
        mStateWait.broadcast();
        LOGV(" SIGNALLED QCS_IDLE in receivejpegpicture");
    }
    print_time();
    LOGV("receiveJpegPicture: X callback done.");
}

void QualcommCameraHardware::receivecamf_timeout(void) {
    LOGV("receivecamf_timeout: E");
    Mutex::Autolock l(&mCamfTimeout);
    camf_timeout_flag = TRUE;
    LOGV("receivecamf_timeout: X");
}
bool QualcommCameraHardware::previewEnabled(){
    Mutex::Autolock l(&mLock);
    return mPreviewCallback != NULL;
}

void QualcommCameraHardware::initCameraFeatures() {
    // Initialize features.
    mCurrentPreviewEffectValue = -1;
    mCurrentWBLightingMode = CAMERA_WB_MIN_MINUS_1;
    mCurrentISOValue = CAMERA_ISO_MAX;
    mCurrentAntiBandingMode = CAMERA_MAX_ANTIBANDING ;
    mCurrentAutoexposureValue = CAMERA_AEC_MAX_MODES;
    mCurrentLensshadingValue = -1;
    mCurrentLedflashValue = LED_MODE_OFF;
}

void  QualcommCameraHardware::setSensorPreviewEffect(int camfd,
                                                     const char* effect)
{
    int ioctlRetVal = TRUE, effectsValue = 1;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_SET_PARM_EFFECT;
    ctrlCmd.length     = sizeof(uint32_t);
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd    = camfd;

    for (int i=0; i<MAX_COLOR_EFFECTS; i++) {
        if (! strcmp(color_effects[i], effect)) {
            LOGV("setSensorPreviewEffect: User selection = %s ", effect);
            effectsValue  = i;
            ctrlCmd.value = (void *)&effectsValue;
            break;
        }
    }
    if( (ctrlCmd.value != NULL) &&
        (effectsValue != mCurrentPreviewEffectValue ) ) {
        mCurrentPreviewEffectValue = effectsValue;
        if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                                &ctrlCmd)) < 0)
        {
            LOGE("setSensorPreviewEffect : ioctl failed. ioctl return "\
                 "value is %d \n", ioctlRetVal);
        }
    } else {
        LOGV("setSensorPreviewEffect: Preview effect unchanged."\
             "Skipping IOCTL ");
    }
}

void QualcommCameraHardware::setSensorWBLighting(int camfd,
                                                 const char* lighting)
{
    int ioctlRetVal = TRUE;
    config3a_wb_t lightingValue;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_SET_PARM_WB;
    ctrlCmd.length     = sizeof(uint32_t);
    ctrlCmd.value      = NULL;
    ctrlCmd.resp_fd    = camfd;

    for (int i = 1; i < MAX_WBLIGHTING_EFFECTS; i++) {
        if (! strcmp(wb_lighting[i], lighting)) {
            LOGV("setSensorWBLighting: User selection = %s", lighting);
            lightingValue = (config3a_wb_t)i;
            ctrlCmd.value = (void *)&lightingValue;
            break;
        }
    }
    if( (ctrlCmd.value != NULL) &&
        (lightingValue != mCurrentWBLightingMode) ) {
        mCurrentWBLightingMode = lightingValue;
        if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                                &ctrlCmd)) < 0)
        {
            LOGE("setSensorWBLighting: ioctl failed. ioctl return "\
                 "value is %d \n", ioctlRetVal);
        }
    } else {
        LOGV("setSensorWBLighting: WB lighting unchanged. Skipping IOCTL");
    }
}

void  QualcommCameraHardware::setAntiBanding(int camfd,
                                             const char* antibanding)
{
    int ioctlRetVal = TRUE;
    camera_antibanding_type antibandvalue;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_SET_PARM_ANTIBANDING;
    ctrlCmd.length     = sizeof(int32_t);
    ctrlCmd.resp_fd    = camfd;

    for (int i=0; i<MAX_ANTI_BANDING_VALUES; i++) {
        if (! strcmp(anti_banding_values[i], antibanding)) {
            LOGV("setAntiBanding: User selection = %s",
                 antibanding);
            if (! strcmp("auto", antibanding)) {
                ctrlCmd.type       = CAMERA_ENABLE_AFD;
                ctrlCmd.length     = 0;
                ctrlCmd.value      = NULL;
                antibandvalue      = (camera_antibanding_type)i;
            } else {
                antibandvalue      = (camera_antibanding_type)i;
                ctrlCmd.value      = (void *)&antibandvalue;
            }
            if( antibandvalue != mCurrentAntiBandingMode ) {
                mCurrentAntiBandingMode = antibandvalue;
                if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                                    &ctrlCmd)) < 0) {
                    LOGE("setAntiBanding:  ioctl failed. ioctl return "\
                         "value is %d \n", ioctlRetVal);
                }
            } else
                LOGV("setAntiBanding: Antibanding value unchanged." \
                     "Skipping IOCTL");
            break;
        }
    }
}

void QualcommCameraHardware::setBrightness(int brightness) {
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;
    LOGV("In setBrightness ...,  :  %d ", brightness);
    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.type       = CAMERA_SET_PARM_BRIGHTNESS;
    ctrlCmd.length     = sizeof(int);
    ctrlCmd.value      = (void *)&brightness;
    ctrlCmd.resp_fd    = camerafd;

    if((ioctlRetVal = ioctl(camerafd, MSM_CAM_IOCTL_CTRL_COMMAND,
                            &ctrlCmd)) < 0)
    {
        LOGE("setBrightness : ioctl failed. ioctl return value is %d \n",
             ioctlRetVal);
    }
}

unsigned char QualcommCameraHardware::native_get_maxZoom(int camfd,
                                                         void *pZm)
{
    unsigned char rc = TRUE;
    int ioctlRetVal;
    struct msm_ctrl_cmd ctrlCmd;

    int32_t *pZoom = (int32_t *)pZm;

    ctrlCmd.type       = CAMERA_GET_PARM_MAXZOOM;
    ctrlCmd.timeout_ms = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.length     = sizeof(int32_t);
    ctrlCmd.value      = pZoom;
    ctrlCmd.resp_fd    = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                            &ctrlCmd)) < 0) {
        LOGE("native_get_maxZoom: ioctl failed... ioctl return "\
             "value is %d \n", ioctlRetVal);
        rc = FALSE;
    }

    memcpy(pZoom, (int32_t *)ctrlCmd.value, sizeof(int32_t));

    rc = ctrlCmd.status;
    return rc;
}

unsigned char QualcommCameraHardware::native_set_zoom(int camfd,
                                                      void *pZm)
{
    unsigned char rc = TRUE;
    int ioctlRetVal;
    struct msm_ctrl_cmd ctrlCmd;

    int32_t *pZoom = (int32_t *)pZm;

    ctrlCmd.type         = CAMERA_SET_PARM_ZOOM;
    ctrlCmd.timeout_ms   = CAMERA_IOCTL_TIMEOUT_MS;
    ctrlCmd.length       = sizeof(int32_t);
    ctrlCmd.value        = pZoom;
    ctrlCmd.resp_fd      = camfd;

    if((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                            &ctrlCmd)) < 0)
    {
        LOGE("native_set_zoom: ioctl failed... ioctl return "\
             "value is %d \n", ioctlRetVal);
        rc = FALSE;
    }

    memcpy(pZoom,(int32_t *)ctrlCmd.value,sizeof(int32_t));
    rc = ctrlCmd.status;
    return rc;
}

void QualcommCameraHardware::initZoom() {
    LOGV("in initZoom E");
    if (mZoomInitialised == FALSE) {
        mZoomValuePrev = 0;
        LOGV("in initZoom :  mZoomValuePrev = %d ", mZoomValuePrev);

        native_get_maxZoom(camerafd, (void *)&pZoom.maximum_value);

        LOGV("initzoom : max zoom value = %d", pZoom.maximum_value);
        mParameters.setMaxZoomValue(pZoom.maximum_value);

        pZoom.current_value = CAMERA_DEF_ZOOM;
        pZoom.step_value    = CAMERA_ZOOM_STEP;
        pZoom.minimum_value = CAMERA_MIN_ZOOM;

        if (pZoom.maximum_value != 0) {
            mZoomInitialised = TRUE;
            pZoom.step_value = 1 ; // for smooth zoom
        }
    }
    LOGV("in initZoom X");
}

void QualcommCameraHardware::setLensshadingValue(int camfd,
                                                 const char* lensshading)
{
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;
    int8_t lens_shading_status;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type       = CAMERA_SET_PARM_ROLLOFF;
    ctrlCmd.length     = sizeof(int8_t);
    ctrlCmd.value      = &lens_shading_status;
    ctrlCmd.resp_fd    = camfd;

    if( !strcmp("enable", lensshading))
        lens_shading_status = TRUE;
    else
        lens_shading_status = FALSE;

    if ( lens_shading_status != mCurrentLensshadingValue ) {
        mCurrentLensshadingValue = lens_shading_status;
        if ((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                                 &ctrlCmd)) < 0)
        {
            LOGE("setLensshadingValue: ioctl failed. ioctl return "\
                 "value is %d \n", ioctlRetVal);
        }
    } else {
        LOGV("setLensshadingValue: Lens shading value unchanged:" \
              "Skipping IOCTL");
    }
}

void QualcommCameraHardware::setAutoexposureValue(int camfd,
                                                  const char* autoexposure)
{
    int ret = TRUE;
    struct msm_ctrl_cmd ctrlCmd;
    camera_auto_exposure_mode_type aec_mode = CAMERA_AEC_CENTER_WEIGHTED;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type       = CAMERA_SET_PARM_EXPOSURE;
    ctrlCmd.length     = sizeof(int);
    ctrlCmd.value      = (void *) &aec_mode;
    ctrlCmd.resp_fd    = camfd;

    for (int i=0; i<MAX_AUTOEXPOSURE_VALUES; i++) {
        if (! strcmp(autoexposurevalues[i], autoexposure)) {
            LOGV("setAutoexposureValue: User selection = %s",
                  autoexposure);
            switch(i)
            {
                case 0:
                    aec_mode = CAMERA_AEC_FRAME_AVERAGE;
                    break;
                case 1:
                    aec_mode = CAMERA_AEC_CENTER_WEIGHTED;
                    break;
                case 2:
                    aec_mode = CAMERA_AEC_SPOT_METERING;
                    break;
                default:
                    LOGE("ERROR : wrong AE mode");
                return;
            }
            if( aec_mode != mCurrentAutoexposureValue) {
                mCurrentAutoexposureValue = aec_mode;
                if ((ret = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                                 &ctrlCmd)) < 0)
                {
                    LOGE("setAutoexposureValue : ioctl failed. ioctl return "\
                         "value is %d \n",ret);
                }
            } else
                LOGV("setAutoexposureValue: AEC Mode unchanged."\
                     "Skipping IOCTL ");

            break;
        }
    }
}

int8_t QualcommCameraHardware::setHJR(int camfd, int8_t hjr_status) {
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type       = CAMERA_SET_PARM_HJR;
    ctrlCmd.length     = sizeof(int8_t);
    ctrlCmd.value      = &hjr_status;
    ctrlCmd.resp_fd = camfd;
    if ((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                             &ctrlCmd)) < 0)
    {
        LOGE("setHJR : ioctl failed. ioctl return "\
             "value is %d \n", ioctlRetVal);
        return FALSE;
    }
    return TRUE;
}

void  QualcommCameraHardware::setISOValue(int camfd, const char* iso) {
    camera_iso_mode_type iso_value = CAMERA_ISO_AUTO;
    int ret = TRUE;
    struct msm_ctrl_cmd ctrlCmd;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type = CAMERA_SET_PARM_ISO;
    ctrlCmd.length = sizeof(int);
    ctrlCmd.value = (void *) &iso_value;
    ctrlCmd.resp_fd = camfd;

    if( !strcmp(iso, "ISO_HJR") ) {
        // ISO with HJR is not supported for raw snapshot
        if( !strcmp(mParameters.getPictureFormat(),"raw") ) {
            LOGE("setISOValue : HJR not supported for raw snapshot.");
            return;
        }
        if( setHJR(camfd, TRUE) == FALSE ) {
            LOGE("setISOValue : setHJR returned FALSE");
            return;
        }
        LOGV("setISOValue: User selection = ISO with HJR");
        iso_value = CAMERA_ISO_DEBLUR;
    } else {
        for (int i=0; i<MAX_ISO_VALUES; i++) {
            if (! strcmp(isovalues[i], iso)) {
                LOGV("setISOValue: User selection = %s", iso);
                iso_value = (camera_iso_mode_type)i;
                break;
            }
        }
    }
    if( iso_value != mCurrentISOValue ) {
        mCurrentISOValue = iso_value;
        if ((ret = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND, &ctrlCmd)) < 0) {
            LOGE("setISOValue: ioctl failed. ioctl return value is %d \n", ret);
        }
    } else
        LOGV("setISOValue: ISO Value unchanged. Skipping IOCTL ");
}


void QualcommCameraHardware::setLedflashValue(int camfd,
                                              const char* ledflash)
{
    int ioctlRetVal = TRUE;
    struct msm_ctrl_cmd ctrlCmd;
    led_mode_t led_flash_value = LED_MODE_OFF;

    ctrlCmd.timeout_ms = 1000;
    ctrlCmd.type       = CAMERA_SET_PARM_LED_MODE;
    ctrlCmd.length     = sizeof(int32_t);
    ctrlCmd.value      = &led_flash_value;
    ctrlCmd.resp_fd    = camfd;

    for (int i=0; i<MAX_LEDFLASH_VALUES; i++) {
        if (! strcmp(ledflashvalues[i], ledflash)) {
            led_flash_value = (led_mode_t)i;
            ctrlCmd.value      = &led_flash_value;
            if( led_flash_value != mCurrentLedflashValue ) {
                mCurrentLedflashValue = led_flash_value;
                LOGV("setLedflashValue: User selection = %s ",ledflash);
                if ((ioctlRetVal = ioctl(camfd, MSM_CAM_IOCTL_CTRL_COMMAND,
                                         &ctrlCmd)) < 0) {
                    LOGE("setLedflashValue : ioctl failed. ioctl return "\
                         "value is %d \n", ioctlRetVal);
                }
            } else
                LOGV("setLedflashValue: LED Mode unchanged. Skipping IOCTL ");
            break;
        }
    }
}

QualcommCameraHardware::MemPool::MemPool(int buffer_size, int num_buffers,
                                         int frame_size,
                                         int frame_offset,
                                         const char *name) :
                                 mBufferSize(buffer_size),
                                 mNumBuffers(num_buffers),
                                 mFrameSize(frame_size),
                                 mFrameOffset(frame_offset),
                                 mBuffers(NULL), mName(name)
{
    // empty
}

void QualcommCameraHardware::MemPool::completeInitialization() {

    // If we do not know how big the frame will be, we wait to allocate
    // the buffers describing the individual frames until we do know their
    // size.

    if (mFrameSize > 0) {
        mBuffers = new sp<MemoryBase>[mNumBuffers];
        for (int i = 0; i < mNumBuffers; i++) {
            mBuffers[i] = new MemoryBase(mHeap,
                                         i * mBufferSize + mFrameOffset,
                                         mFrameSize);
        }
    }
}

void QualcommCameraHardware::MemPool::completeInitializationnew() {

    LOGD("QualcommCameraHardware::MemPool::completeInitializationnew");

    if (mFrameSize > 0) {
        mBuffers = new sp<MemoryBase>[mNumBuffers];
        for (int i = 0; i < mNumBuffers; i++) {
            LOGI("SFbufs: i = %d mBufferSize = %d mFrameOffset = %d "\
                 "mFrameSize = %d\n", i, mBufferSize, mFrameOffset,
                  mFrameSize);
            mBuffers[i] = new MemoryBase(mHeapnew[i], 0, mFrameSize);
        }
    }
}

QualcommCameraHardware::AshmemPool::AshmemPool(int buffer_size,
                                               int num_buffers,
                                               int frame_size,
                                               int frame_offset,
                                               const char *name) :
    QualcommCameraHardware::MemPool(buffer_size,
                                    num_buffers,
                                    frame_size,
                                    frame_offset,
                                    name)
{
    LOGV("constructing MemPool %s backed by ashmem: "
         "%d frames @ %d bytes, offset %d, "
         "buffer size %d",
         mName, num_buffers, frame_size, frame_offset, buffer_size);

        int page_mask = getpagesize() - 1;
        int ashmem_size = buffer_size * num_buffers;
        ashmem_size += page_mask;
        ashmem_size &= ~page_mask;

        mHeap = new MemoryHeapBase(ashmem_size);
        completeInitialization();
}

QualcommCameraHardware::PmemPool::PmemPool(const char *pmem_pool,
                                           int buffer_size, int num_buffers,
                                           int frame_size,
                                           int frame_offset,
                                           const char *name,
                                           int flag) :
    QualcommCameraHardware::MemPool(buffer_size,
                                    num_buffers,
                                    frame_size,
                                    frame_offset,
                                    name)
{
    LOGV("constructing MemPool %s backed by pmem pool %s: "
         "%d frames @ %d bytes, offset %d, buffer size %d",
          mName, pmem_pool, num_buffers, frame_size, frame_offset,
          buffer_size);

    ptypeflag = flag;

    // Make a new mmap'ed heap that can be shared across processes.
    mAlignedSize = (buffer_size * num_buffers);

    sp<MemoryHeapBase> masterHeap = new MemoryHeapBase(pmem_pool,
                                                       mAlignedSize, 0);
    sp<MemoryHeapPmem> pmemHeap = new MemoryHeapPmem(masterHeap, 0);
    if (pmemHeap->getHeapID() >= 0) {
        pmemHeap->slap();
        masterHeap.clear();
        mHeap = pmemHeap;
        pmemHeap.clear();

        mFd = mHeap->getHeapID();
        if (::ioctl(mFd, PMEM_GET_SIZE, &mSize)) {
        LOGE("pmem pool %s ioctl(PMEM_GET_SIZE) error %s (%d)",
             pmem_pool, ::strerror(errno), errno);
        mHeap.clear();
        return;
        }

        LOGE("pmem pool %s ioctl(PMEM_GET_SIZE) is %ld",
             pmem_pool,
             mSize.len);

        completeInitialization();
    } else {
        LOGE("pmem pool %s error: could not create master heap!",
             pmem_pool);
    }
}

QualcommCameraHardware::PmemPool::PmemPool(const char *pmem_pool,
                                           int buffer_size, int num_buffers,
                                           int frame_size,
                                           int frame_offset,
                                           const char *name) :
    QualcommCameraHardware::MemPool(buffer_size,
                                    num_buffers,
                                    frame_size,
                                    frame_offset,
                                    name)
{
    // Create separate heaps for each buffer
    sp<MemoryHeapBase> masterHeap;
    sp<MemoryHeapPmem> pmemHeap;

    ptypeflag = 0;

    for (int i = 0; i < num_buffers; i++) {
        masterHeap = new MemoryHeapBase(pmem_pool, buffer_size, 0);
        pmemHeap = new MemoryHeapPmem(masterHeap, 0);
        LOGE("pmemheap: id = %d base = %x", (int)pmemHeap->getHeapID(),
             (unsigned int)pmemHeap->base());
        if (pmemHeap->getHeapID() >= 0) {
            pmemHeap->slap();
            masterHeap.clear();
            mHeapnew[i] = pmemHeap;
            pmemHeap.clear();

            mFd = mHeapnew[i]->getHeapID();
            if (::ioctl(mFd, PMEM_GET_SIZE, &mSize)) {
                LOGE("pmem pool %s ioctl(PMEM_GET_SIZE) error %s (%d)",
                     pmem_pool, ::strerror(errno), errno);
                mHeapnew[i].clear();
                return;
            }

            LOGE("pmem pool %s ioctl(PMEM_GET_SIZE) is %ld",
                 pmem_pool, mSize.len);
        } else {
            LOGE("pmem pool %s error: could not create master heap!",
                  pmem_pool);
        }
    }
    completeInitializationnew();
}

QualcommCameraHardware::PreviewPmemPool::PreviewPmemPool(
        int buffer_size, int num_buffers,
        int frame_size,
        int frame_offset,
        const char *name,
        int flag) :
    QualcommCameraHardware::PmemPool("/dev/pmem_adsp",
        buffer_size,
        num_buffers,
        frame_size,
        frame_offset,
        name,
        flag)
{
    LOGV("constructing PreviewPmemPool");
    if (initialized()) {
        //NOTE : SOME PREVIEWPMEMPOOL SPECIFIC CODE MAY BE ADDED
    }
}

QualcommCameraHardware::PreviewPmemPool::PreviewPmemPool(
        int buffer_size, int num_buffers,
        int frame_size,
        int frame_offset,
        const char *name) :
    QualcommCameraHardware::PmemPool("/dev/pmem_adsp",
        buffer_size,
        num_buffers,
        frame_size,
        frame_offset,
        name)
{
    LOGD("QualcommCameraHardware::PreviewPmemPool::PreviewPmemPool");
    LOGV("constructing PreviewPmemPool");
    if (initialized()) {
        //NOTE : SOME PREVIEWPMEMPOOL SPECIFIC CODE MAY BE ADDED
    }
}

QualcommCameraHardware::PreviewPmemPool::~PreviewPmemPool() {
    LOGV("destroying PreviewPmemPool");
    if(initialized()) {
        LOGV("destroying PreviewPmemPool");
    }
}

QualcommCameraHardware::RawPmemPool::RawPmemPool(
        const char *pmem_pool,
        int buffer_size, int num_buffers,
        int frame_size,
        int frame_offset,
        const char *name) :
    QualcommCameraHardware::PmemPool(pmem_pool,
        buffer_size,
        num_buffers,
        frame_size,
        frame_offset,
        name, 1)
{
    LOGV("constructing RawPmemPool");

    if (initialized()) {

        //NOTE : SOME RAWPMEMPOOL SPECIFIC CODE MAY BE ADDED

    }
}

QualcommCameraHardware::RawPmemPool::~RawPmemPool() {
    LOGV("destroying RawPmemPool");
    if(initialized()) {
        LOGV("releasing RawPmemPool memory");
    }
}

QualcommCameraHardware::MemPool::~MemPool() {
    LOGV("destroying MemPool %s", mName);
    if (mFrameSize > 0)
        delete [] mBuffers;
    if (mHeap != NULL)
        mHeap.clear();
    LOGV("destroying MemPool %s completed", mName);
}

status_t QualcommCameraHardware::MemPool::dump(int fd,
                                          const Vector<String16>& args) const
{
    const size_t SIZE = 256;
    char buffer[SIZE];
    String8 result;
    snprintf(buffer, 255, "QualcommCameraHardware::AshmemPool::dump\n");
    result.append(buffer);
    if (mName) {
        snprintf(buffer, 255, "mem pool name (%s)\n", mName);
        result.append(buffer);
    }
    if (mHeap != 0) {
        snprintf(buffer, 255, "heap base(%p), size(%d), flags(%d), "\
                 "device(%s)\n", mHeap->getBase(), mHeap->getSize(),
                 mHeap->getFlags(), mHeap->getDevice());
        result.append(buffer);
    }
    snprintf(buffer, 255, "buffer size (%d), number of buffers (%d),"
             " frame size(%d), and frame offset(%d)\n",
             mBufferSize, mNumBuffers, mFrameSize, mFrameOffset);
    result.append(buffer);
    write(fd, result.string(), result.size());
    return NO_ERROR;
}

static void mm_camframe_callback(struct msm_frame * frame) {
    sp<QualcommCameraHardware> obj = QualcommCameraHardware::getInstance();
    if (obj != 0) {
        obj->receivePreviewFrame(frame);
    }
}

static void receivejpegfragment_callback(uint8_t *buff_ptr ,
                                         uint32_t buff_size)
{
    sp<QualcommCameraHardware> obj = QualcommCameraHardware::getInstance();
    if (obj != 0) {
        obj->receiveJpegPictureFragment(buff_ptr,buff_size);
    }
}

static void receivejpeg_callback(void) {
    sp<QualcommCameraHardware> obj = QualcommCameraHardware::getInstance();
    if (obj != 0) {
        obj->receiveJpegPicture();
    }
}

static void camf_timeout_cb(void) {
    sp<QualcommCameraHardware> obj = QualcommCameraHardware::getInstance();
    if (obj != 0) {
        obj->receivecamf_timeout();
    }
}

}; // namespace android
