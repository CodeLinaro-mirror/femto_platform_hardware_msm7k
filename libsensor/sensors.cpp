/*
  *  Copyright (c) 2012, The Linux Foundation. All rights reserved.
  *
  *  part of the code is from
  *  (c) Copyright Bosch Sensortec GmbH 2011
  *
  *   Redistribution and use in source and binary forms, with or without
  *   modification, are permitted provided that the following conditions are
  *   met:
  *
  *  	 * Redistributions of source code must retain the above copyright
  *  	    notice, this list of conditions and the following disclaimer.
  *  	 * Redistributions in binary form must reproduce the above
  *  	    copyright notice, this list of conditions and the following
  *  	    disclaimer in the documentation and/or other materials provided
  *  	    with the distribution.
  *  	 * Neither the name of the author nor the names of its
  *  	    contributors may be used to endorse or promote products derived
  *  	    from this software without specific prior written permission.
  *
  *
  *   THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
  *   WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
  *   MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
  *   ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
  *   BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
  *   CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
  *   SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
  *   BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
  *   WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
  *   OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
  *   IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#define LOG_NDEBUG 1
#define LOG_TAG "native_sensors"
#include <cutils/log.h>
#include <hardware/sensors.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <linux/input.h>
#include <cutils/atomic.h>

#define SENSOR_LIS3DH		1
#define SENSOR_MPU3050		2

#define MAX_SENSORS		2

#define LIS3DH_CONVERT		((GRAVITY_EARTH) / 1024)
#define MPU3050_CONVERT	(M_PI / (180 * 16.4))
#define MPU3050_CONVERTX	(-MPU3050_CONVERT)
#define MPU3050_CONVERTY	( MPU3050_CONVERT)
#define MPU3050_CONVERTZ	(-MPU3050_CONVERT)

#define INPUT_DIR		"/dev/input"
#define INPUT_CLASS_DIR		"/sys/class/input"

#define ARRAY_SIZE(a) 		(sizeof(a) / sizeof(a[0]))

struct sensors_poll_context_t {
	struct sensors_poll_device_t device;

	/* for each sensor */
	int fd[MAX_SENSORS];
	int enabled[MAX_SENSORS];
	char class_path[MAX_SENSORS][256];

	sensors_vec_t last_sample[MAX_SENSORS];
};

static const struct sensor_t sSensorList[] = {

	{ 	"lis3dh_acc",	/* name */
		"ST Micro",	/* vendor */
		1,		/* version */
		SENSOR_LIS3DH,	/* handle */

		SENSOR_TYPE_ACCELEROMETER,	/* type */
		2.0f*9.81f,	/* max range */
		0.001f*9.81f,	/* resolution */
		0.2f,		/* power */
		2000,		/* minDelay in us */
		{ }
	},
	{ 	"MPU3050",	/* name */
		"Invensense",	/* vendor */
		1,		/* version */
		SENSOR_MPU3050,	/* handle */

		SENSOR_TYPE_GYROSCOPE,	/* type */
		35.0f,	/* max range, at least 17.45 rad/s */
		0.06f,	/* resolution */
		0.2f,		/* power */
		2000,		/* minDelay in us */
		{ }
	},
};

static int sensor_get_class_path(sensors_poll_context_t *dev, int index, const char *sensorname);
static int open_input_device(const char* sensorname);

static int sensor_close(struct hw_device_t *device)
{
	int i;
	int status = -EINVAL;
	sensors_poll_context_t *dev = (sensors_poll_context_t *)device;

	ALOGV("sensor_close enter");
	if (dev) {
		for (i = 0; i < MAX_SENSORS; i++) {
			if (dev->enabled[i]) {
				close(dev->fd[i]);
				dev->enabled[i] = 0;
				dev->fd[i] = -1;
			}
		}

		delete dev;
	}

	return 0;
}

static int sensor_activate(struct sensors_poll_device_t *device,
		int handle, int enabled)
{
	int index;
	int status = 0;
	sensors_poll_context_t *dev = (sensors_poll_context_t *)device;

	ALOGV("sensor_activate %s handle=%d", enabled ? "enable" : "disable", handle);
	if ((dev == NULL) || (handle > MAX_SENSORS) || (handle < 1))
		return -EINVAL;

	index = handle - 1;
	ALOGV("sensor_activate %s %s enter", enabled ? "enable" : "disable", sSensorList[index].name);

	if ((!dev->enabled[index]) && (enabled)) {
		dev->fd[index] = open_input_device(sSensorList[index].name);
		if (dev->fd < 0) {
			ALOGE("fail to open sensor %s", sSensorList[index].name);
			status = -EINVAL;
		}
		else {
			ALOGV("sensor %s opened", sSensorList[index].name);

			/* open the sysfs entry so that delay can be set */
			if(sensor_get_class_path(dev, index, sSensorList[index].name) < 0) {
				ALOGE("sensor get class path error for %s", sSensorList[index].name);
				close(dev->fd[index]);
				status = -EINVAL;
			}
			else {
				dev->enabled[index] = enabled;
				dev->last_sample[index].x = 0;
				dev->last_sample[index].y = 0;
				dev->last_sample[index].z = 0;
			}
		}
	}
	else if ((dev->enabled[index] != 0) && (!enabled)){
		ALOGV("sensor %s closed", sSensorList[index].name);
		close(dev->fd[index]);
		dev->enabled[index] = 0;
		dev->fd[index] = - 1;
	}

	return status;
}

static int set_sysfs_input_attr(char *class_path,
				const char *attr, char *value, int len)
{
	char path[256];
	int fd;
	if (class_path == NULL || *class_path == '\0'
	    || attr == NULL || value == NULL || len < 1) {
		return -EINVAL;
	}
	snprintf(path, sizeof(path), "%s/%s", class_path, attr);
	path[sizeof(path) - 1] = '\0';
	fd = open(path, O_RDWR);
	if (fd < 0) {
		ALOGE("fail to open %s", path);
		return -errno;
	}
	if (write(fd, value, len) < 0) {
		ALOGE("fail to write %s", path);
		close(fd);
		return -errno;
	}
	close(fd);

	return 0;
}

static int sensor_setDelay(struct sensors_poll_device_t *device,
		int handle, int64_t ns) {

	int index;
	int ms;
	int bytes;
	char buffer[20];

	sensors_poll_context_t *dev = (sensors_poll_context_t *)device;

	if ((dev == NULL) || (handle > MAX_SENSORS) || (handle < 1))
		return -EINVAL;

	index = handle - 1;
	ALOGV("sensor_setDelay %s %d ms", sSensorList[index].name, (int)(ns/1000000));

	if (!dev->enabled[index])
		return -EINVAL;

	ms = ns/1000000;

	bytes = snprintf(buffer, sizeof(buffer), "%d\n", ms);

	return set_sysfs_input_attr(dev->class_path[index], "device/pollrate_ms", buffer, bytes);
}

static int get_vec_event(sensors_poll_context_t *dev, int index,
		sensors_event_t *data, int pos)
{
	int status;
	struct input_event event;

	do {
		status = read(dev->fd[index], &event, sizeof(event));

		if (status == sizeof(event)) {
			if (event.type == EV_ABS) {

				switch (event.code) {
					case ABS_X:
						dev->last_sample[index].x = event.value;
						break;
					case ABS_Y:
						dev->last_sample[index].y = event.value;
						break;
					case ABS_Z:
						dev->last_sample[index].z = event.value;
						break;
				}
			} else if (event.type == EV_SYN) {
				data[pos].version = sizeof(sensors_event_t);
				data[pos].timestamp =
				(int64_t)((int64_t)event.time.tv_sec * 1000000000
						+ (int64_t)event.time.tv_usec * 1000);

				data[pos].sensor = index + 1; //handle
				data[pos].type = sSensorList[index].type;
				data[pos].acceleration.status = SENSOR_STATUS_ACCURACY_LOW;

				// adjust the range
				switch (index + 1) {
				case SENSOR_LIS3DH:
					data[pos].data[0] = dev->last_sample[index].x * LIS3DH_CONVERT;
					data[pos].data[1] = dev->last_sample[index].y * LIS3DH_CONVERT;
					data[pos].data[2] = dev->last_sample[index].z * LIS3DH_CONVERT;
					ALOGV("lis3dh: %f, %f, %f", data[pos].data[0], data[pos].data[1], data[pos].data[2]);
					break;

				case SENSOR_MPU3050:
					data[pos].data[0] = dev->last_sample[index].x * MPU3050_CONVERTX;
					data[pos].data[1] = dev->last_sample[index].y * MPU3050_CONVERTY;
					data[pos].data[2] = dev->last_sample[index].z * MPU3050_CONVERTZ;
					ALOGV("MPU3050: %f, %f, %f", data[pos].data[0], data[pos].data[1], data[pos].data[2]);
				default:
					break;
				}

				return 1;
			}
		}
	} while (status > 0);

	return 0;
}

static int sensor_poll(struct sensors_poll_device_t *device,
		sensors_event_t* data, int count)
{
	struct pollfd fds[MAX_SENSORS];
	int i;
	int pos = 0;
	int timeout_msecs = 1000;
	int status = 0;

	sensors_poll_context_t *dev = (sensors_poll_context_t *)device;

	ALOGV("sensor_poll enter");

	if ((dev == NULL) || (data == NULL) || (count < 1))
		return -EINVAL;

	do {
		for (i = 0; i < MAX_SENSORS; i++) {
			fds[i].fd = dev->fd[i];
			if (dev->enabled[i]) {
				fds[i].events = POLLIN | POLLRDBAND;
			}
		}

		status = poll(fds, MAX_SENSORS, timeout_msecs);
		if (status > 0) {
			ALOGV("poll return %d", status);

			/* some event occured */
			for (i = 0; i< MAX_SENSORS && pos < count; i++) {
				if (fds[i].revents & (POLLIN | POLLRDBAND)) {
					// read the events out
					pos += get_vec_event(dev, i, data, pos);
				}
			}

			ALOGV("sensor_poll return %d event", pos);

			return pos;
		}
		ALOGV("poll timeout");
	} while (status == 0);

	return -1;
}

static int sensor_get_class_path(sensors_poll_context_t *dev, int index, const char *sensorname)
{
	char buf[256];
	int res;
	DIR *dir;
	struct dirent *de;
	int fd = -1;
	int found = 0;

	dir = opendir(INPUT_CLASS_DIR);
	if (dir == NULL)
		return -1;

	while((de = readdir(dir))) {
		// looking for sub-dir with name "inputX"
		if (strncmp(de->d_name, "input", strlen("input")) != 0) {
		    continue;
		}

		snprintf(dev->class_path[index], sizeof(dev->class_path[index]),
				"%s/%s", INPUT_CLASS_DIR, de->d_name);
		snprintf(buf, sizeof(buf), "%s/name", dev->class_path[index]);

		fd = open(buf, O_RDONLY);
		if (fd < 0) {
		    continue;
		}
		if ((res = read(fd, buf, sizeof(buf))) <= 0) {
		    close(fd);
		    continue;
		}
		buf[res - 1] = '\0';
		if (strcmp(buf, sensorname) == 0) {
		    found = 1;
		    close(fd);
		    break;
		}

		close(fd);
		fd = -1;
	}
	closedir(dir);

	if (found) {
		return 0;
	}else {
		*dev->class_path[index] = '\0';
		return -1;
	}
}

static int open_input_device(const char* sensorname)
{
	char *filename;
	int fd;
	DIR *dir;
	struct dirent *de;
	char name[80];
	char devname[256];

	dir = opendir(INPUT_DIR);
	if (dir == NULL)
		return -1;

	// input directory name
	strncpy(devname, INPUT_DIR, sizeof(devname) - 1);

	filename = devname + strlen(INPUT_DIR);
	*filename++ = '/';

	while ((de = readdir(dir))) {
		if (((de->d_name[0] == '.') && (de->d_name[1] == '\0')) ||
		    ((de->d_name[1] == '.') && (de->d_name[2] == '\0')) ||
		    (strlen(INPUT_DIR) + 1 + strlen(de->d_name) > sizeof(devname) - 1))
			continue;

		// add the dev node name
		strncpy(filename, de->d_name, sizeof(devname) - 2 - strlen(INPUT_DIR));
		devname[sizeof(devname)-1] = '\0';

		fd = open(devname, O_RDWR);
		if (fd < 0) {
			continue;
		}

		if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), &name) < 1) {
			name[0] = '\0';
		}

		if (strcmp(name, sensorname)) {
			close(fd);
			continue;
		}

		/* found the matching device */
		closedir(dir);
		return fd;
	}

	closedir(dir);
	return -1;
}

static int sensors__get_sensors_list(struct sensors_module_t* module,
		struct sensor_t const** list)
{
	*list = sSensorList;

	return ARRAY_SIZE(sSensorList);
}

static int open_sensors(const struct hw_module_t* module, const char* name,
		struct hw_device_t** device)
{
	int i;
	int status = 0;

	sensors_poll_context_t *dev = new sensors_poll_context_t();
	memset(&dev->device, 0, sizeof(sensors_poll_device_t));

	dev->device.common.tag 		= HARDWARE_DEVICE_TAG;
	dev->device.common.version  = 1;
	dev->device.common.module   = const_cast<hw_module_t*>(module);
	dev->device.common.close    = sensor_close;
	dev->device.activate        = sensor_activate;
	dev->device.setDelay        = sensor_setDelay;
	dev->device.poll            = sensor_poll;

	for (i = 0; i < MAX_SENSORS; i++) {
		dev->fd[i] = -1;
		dev->enabled[i] = 0;
		dev->class_path[i][0] = '\0';
	}
	*device = &dev->device.common;

	ALOGV("sensor module open");

	return status;
}

static struct hw_module_methods_t sensors_module_methods = {
	open : open_sensors
};

struct sensors_module_t HAL_MODULE_INFO_SYM = {
	common :{
		tag : HARDWARE_MODULE_TAG,
		version_major : 2,
		version_minor : 0,
		id : SENSORS_HARDWARE_MODULE_ID,
		name : "fluid sensor module",
		author : "Quic Inc",
		methods : &sensors_module_methods,
		dso : NULL,
		reserved : {},
	},

	get_sensors_list : sensors__get_sensors_list
};
