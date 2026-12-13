// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/slab.h>
#include <linux/ioctl.h>

#define DEVICE_NAME "group7"
#define CLASS_NAME "group7"
#define BUFFER_SIZE 4096
#define GROUP7_IOCTL_MAGIC 'G'
#define GROUP7_IOCTL_CLEAR _IO(GROUP7_IOCTL_MAGIC, 1)

static dev_t dev_number;
static struct cdev group_cdev;
static struct class *group_class;
static struct device *group_device;

static char device_buffer[BUFFER_SIZE];
static size_t buffer_count;
static DEFINE_MUTEX(buffer_mutex);
static DECLARE_WAIT_QUEUE_HEAD(read_queue);

static int group_open(struct inode *inode, struct file *file)
{
    return 0;
}

static int group_release(struct inode *inode, struct file *file)
{
    return 0;
}

static ssize_t group_read(struct file *file, char __user *user_buffer,
                          size_t count, loff_t *offset)
{
    size_t bytes_to_read;

    if (count == 0)
        return 0;

    if (file->f_flags & O_NONBLOCK) {
        if (READ_ONCE(buffer_count) == 0)
            return -EAGAIN;
    } else {
        if (wait_event_interruptible(read_queue,
                                     READ_ONCE(buffer_count) > 0))
            return -ERESTARTSYS;
    }

    if (mutex_lock_interruptible(&buffer_mutex))
        return -ERESTARTSYS;

    if (buffer_count == 0) {
        mutex_unlock(&buffer_mutex);
        return -EAGAIN;
    }

    bytes_to_read = min(count, buffer_count);

    if (copy_to_user(user_buffer, device_buffer, bytes_to_read)) {
        mutex_unlock(&buffer_mutex);
        return -EFAULT;
    }

    memmove(device_buffer, device_buffer + bytes_to_read,
            buffer_count - bytes_to_read);

    buffer_count -= bytes_to_read;

    mutex_unlock(&buffer_mutex);

    return bytes_to_read;
}

static ssize_t group_write(struct file *file, const char __user *user_buffer,
                           size_t count, loff_t *offset)
{
    size_t bytes_to_write;

    if (count == 0)
        return 0;

    if (mutex_lock_interruptible(&buffer_mutex))
        return -ERESTARTSYS;

    bytes_to_write = min(count, (size_t)(BUFFER_SIZE - buffer_count));

    if (bytes_to_write == 0) {
        mutex_unlock(&buffer_mutex);
        return -ENOSPC;
    }

    if (copy_from_user(device_buffer + buffer_count,
                       user_buffer, bytes_to_write)) {
        mutex_unlock(&buffer_mutex);
        return -EFAULT;
    }

    buffer_count += bytes_to_write;

    mutex_unlock(&buffer_mutex);

    wake_up_interruptible(&read_queue);

    return bytes_to_write;
}

static long group_ioctl(struct file *file, unsigned int command,
                        unsigned long argument)
{
    size_t previous_count;

    if (command != GROUP7_IOCTL_CLEAR)
        return -ENOTTY;

    if (mutex_lock_interruptible(&buffer_mutex))
        return -ERESTARTSYS;

    previous_count = buffer_count;
    buffer_count = 0;

    mutex_unlock(&buffer_mutex);
    wake_up_interruptible(&read_queue);

    return previous_count;
}

static const struct file_operations group_fops = {
    .owner = THIS_MODULE,
    .open = group_open,
    .release = group_release,
    .read = group_read,
    .write = group_write,
    .unlocked_ioctl = group_ioctl,
    .llseek = noop_llseek,
};

static int __init group_init(void)
{
    int result;

    result = alloc_chrdev_region(&dev_number, 0, 1, DEVICE_NAME);
    if (result < 0)
        return result;

    cdev_init(&group_cdev, &group_fops);
    group_cdev.owner = THIS_MODULE;

    result = cdev_add(&group_cdev, dev_number, 1);
    if (result < 0)
        goto unregister_region;

    group_class = class_create(CLASS_NAME);
    if (IS_ERR(group_class)) {
        result = PTR_ERR(group_class);
        goto delete_cdev;
    }

    group_device = device_create(group_class, NULL, dev_number,
                                 NULL, DEVICE_NAME);
    if (IS_ERR(group_device)) {
        result = PTR_ERR(group_device);
        goto destroy_class;
    }

    pr_info("JugarOS group7: device registered successfully\n");
    return 0;

destroy_class:
    class_destroy(group_class);
delete_cdev:
    cdev_del(&group_cdev);
unregister_region:
    unregister_chrdev_region(dev_number, 1);
    return result;
}

static void __exit group_exit(void)
{
    device_destroy(group_class, dev_number);
    class_destroy(group_class);
    cdev_del(&group_cdev);
    unregister_chrdev_region(dev_number, 1);

    pr_info("JugarOS group7: device removed\n");
}

module_init(group_init);
module_exit(group_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("JugarOS Group 7");
MODULE_DESCRIPTION("Group 7 character device driver with mutex and ioctl");
MODULE_VERSION("1.0");
