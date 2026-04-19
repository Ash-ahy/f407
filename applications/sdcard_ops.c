// /*
//  * Copyright (c) 2006-2025, RT-Thread Development Team
//  *
//  * SPDX-License-Identifier: Apache-2.0
//  *
//  * Change Logs:
//  * Date           Author       Notes
//  * 2025-09-11     RT-Thread    SD card operations module
//  */

// #include <rtthread.h>
// #include <rtdevice.h>
// #include <dfs_fs.h>
// #include <sys/stat.h>
// #include <dirent.h>
// #include <string.h>

// #define DBG_TAG "sdcard"
// #define DBG_LVL DBG_LOG
// #include <rtdbg.h>

// /* ========== SD卡文件操作测试函数 ========== */
// void sdcard_file_test(void)
// {
//     rt_kprintf("\n=== 开始SD卡文件操作测试 ===\n");
    
//     /* 1. 列出目录内容 */
//     rt_kprintf("1. 列出根目录内容：\n");
//     DIR *dir = opendir("/");
//     if (dir != RT_NULL)
//     {
//         struct dirent *entry;
//         int file_count = 0;
//         int dir_count = 0;
        
//         while ((entry = readdir(dir)) != RT_NULL)
//         {
//             if (entry->d_type == DT_DIR)
//             {
//                 rt_kprintf("  [DIR]  %s\n", entry->d_name);
//                 dir_count++;
//             }
//             else
//             {
//                 rt_kprintf("  [FILE] %s\n", entry->d_name);
//                 file_count++;
//             }
//         }
//         closedir(dir);
//         rt_kprintf("  总计：%d个文件，%d个目录\n", file_count, dir_count);
//     }
//     else
//     {
//         rt_kprintf("  错误：无法打开根目录\n");
//     }
    
//     /* 2. 创建测试文件 */
//     rt_kprintf("\n2. 创建测试文件：\n");
//     FILE *fp = fopen("/test.txt", "w");
//     if (fp != RT_NULL)
//     {
//         const char *test_data = "Hello RT-Thread!\nThis is a test file.\nCreated by STM32F407.\n";
//         int written = fwrite(test_data, 1, strlen(test_data), fp);
//         fclose(fp);
//         rt_kprintf("  成功创建test.txt，写入%d字节\n", written);
//     }
//     else
//     {
//         rt_kprintf("  错误：无法创建test.txt\n");
//     }
    
//     /* 3. 读取测试文件 */
//     rt_kprintf("\n3. 读取测试文件：\n");
//     fp = fopen("/test.txt", "r");
//     if (fp != RT_NULL)
//     {
//         char buffer[256];
//         int read_count = fread(buffer, 1, sizeof(buffer) - 1, fp);
//         buffer[read_count] = '\0';
//         fclose(fp);
//         rt_kprintf("  成功读取test.txt，%d字节内容：\n", read_count);
//         rt_kprintf("  %s", buffer);
//     }
//     else
//     {
//         rt_kprintf("  错误：无法读取test.txt\n");
//     }
    
//     /* 4. 创建目录 */
//     rt_kprintf("\n4. 创建测试目录：\n");
//     if (mkdir("/test_dir", 0755) == 0)
//     {
//         rt_kprintf("  成功创建test_dir目录\n");
        
//         /* 在目录中创建文件 */
//         fp = fopen("/test_dir/subfile.txt", "w");
//         if (fp != RT_NULL)
//         {
//             const char *sub_data = "This is a file in subdirectory.\n";
//             fwrite(sub_data, 1, strlen(sub_data), fp);
//             fclose(fp);
//             rt_kprintf("  成功在test_dir中创建subfile.txt\n");
//         }
//     }
//     else
//     {
//         rt_kprintf("  错误：无法创建test_dir目录\n");
//     }
    
//     /* 5. 再次列出目录内容 */
//     rt_kprintf("\n5. 再次列出根目录内容：\n");
//     dir = opendir("/");
//     if (dir != RT_NULL)
//     {
//         struct dirent *entry;
//         while ((entry = readdir(dir)) != RT_NULL)
//         {
//             if (entry->d_type == DT_DIR)
//             {
//                 rt_kprintf("  [DIR]  %s\n", entry->d_name);
//             }
//             else
//             {
//                 rt_kprintf("  [FILE] %s\n", entry->d_name);
//             }
//         }
//         closedir(dir);
//     }
    
//     rt_kprintf("\n=== SD卡文件操作测试完成 ===\n");
// }

// /* ========== SD卡挂载线程 ========== */
// void sdcard_thread_entry(void *parameter)
// {
//     rt_kprintf("SD卡挂载线程启动\n");
    
//     /* 等待设备注册完成 */
//     rt_thread_mdelay(2000);
    
//     /* 检查sd0设备是否存在 */
//     rt_device_t sd_device = rt_device_find("sd0");
//     if (sd_device == RT_NULL)
//     {
//         rt_kprintf("错误：找不到sd0设备\n");
//         return;
//     }
//     rt_kprintf("找到sd0设备\n");
    
//     /* 挂载SD卡 */
//     rt_kprintf("尝试挂载SD卡...\n");
    
//     if (dfs_mount("sd0", "/", "elm", 0, 0) == 0)
//     {
//         rt_kprintf("SD卡挂载成功\n");
//         /* 挂载成功后进行文件操作测试 */
//         sdcard_file_test();
//     }
//     else
//     {
//         rt_kprintf("SD卡挂载失败\n");
//         rt_kprintf("建议：\n");
//         rt_kprintf("1. 检查SD卡是否损坏\n");
//         rt_kprintf("2. 尝试在电脑上格式化SD卡为FAT32\n");
//         rt_kprintf("3. 检查SD卡连接\n");
//     }
    
//     /* 保持线程运行 */
//     while (1)
//     {
//         rt_thread_mdelay(10000);
//     }
// }

