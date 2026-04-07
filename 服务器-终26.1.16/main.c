#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <direct.h>
#include <stdlib.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(linker,"/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
#pragma comment(linker,"/NODEFAULTLIB:libc.lib")

#define PASSWORD "123"     // 一级密码（添加功能）
#define PASSWORD2 "456"    // 二级密码（删除功能）
#define PORT 8888
#define BUFFER_SIZE 4096

typedef struct {
    char name[50];
    char id[20];
    char size[50];
    char from[50];
    char type[50];
} G;

static char g_csv_path[512] = { 0 };
static CRITICAL_SECTION csFile;

static void build_paths(void) {
    if (g_csv_path[0] != '\0') return;
    char exe_full[512];
    GetModuleFileNameA(NULL, exe_full, sizeof(exe_full));//获取当前exe文件的完整路径并存入exe_full中
    char* last_slash = strrchr(exe_full, '\\');
    if (last_slash) *last_slash = '\0';
    char data_dir[512];
    snprintf(data_dir, sizeof(data_dir), "%s\\data", exe_full);
    CreateDirectoryA(data_dir, NULL);
    snprintf(g_csv_path, sizeof(g_csv_path), "%s\\data\\goods.csv", exe_full);
}

bool file_exists(const char* filename) {
    FILE* f = fopen(filename, "r");
    if (f) { fclose(f); return true; }
    return false;
}

void init_csv(G g) {
    if (file_exists(g_csv_path)) return;
    EnterCriticalSection(&csFile);//锁定文件访问权限，防止其他线程在此时操作
    FILE* f1 = fopen(g_csv_path, "w");
    if (f1) {
        fprintf(f1, "%s,%s,%s,%s,%s\n", g.name, g.id, g.size, g.from, g.type);
        fclose(f1);
    }
    LeaveCriticalSection(&csFile);//解锁文件访问权限
}

void add_csv(G g) {
    EnterCriticalSection(&csFile);
    FILE* f1 = fopen(g_csv_path, "a");
    if (f1 == NULL) {
        LeaveCriticalSection(&csFile);
        return;
    }
    fprintf(f1, "%s,%s,%s,%s,%s\n", g.name, g.id, g.size, g.from, g.type);
    fclose(f1);
    LeaveCriticalSection(&csFile);
}

char* get_all_records(void) {
    static char result[BUFFER_SIZE * 10];
    strcpy(result, "打开成功!!!\n");
    EnterCriticalSection(&csFile);
    FILE* f2 = fopen(g_csv_path, "r");
    if (f2 == NULL) {
        LeaveCriticalSection(&csFile);
        return "ERROR|文件打开失败!";
    }
    char line[256];
    int num1 = 0;
    char header[] = "========================= 所有物品信息 =========================\n       名称       序号       规格         厂家         类型\n";
    strcat(result, header);
    fgets(line, sizeof(line), f2);
    while (fgets(line, sizeof(line), f2)) {
        line[strcspn(line, "\n")] = 0;
        char* name = strtok(line, ",");
        char* id = strtok(NULL, ",");
        char* size = strtok(NULL, ",");
        char* from = strtok(NULL, ",");
        char* type = strtok(NULL, ",");
        if (name && id && size && from && type) {
            char record[256];
            snprintf(record, sizeof(record), "%-15s | %-5s | %-10s | %-10s | %-10s\n",
                name, id, size, from, type);
            strcat(result, record);
            num1++;
        }
    }
    if (num1 == 0) {
        strcat(result, "暂无物品记录。\n");
    }
    else {
        char count[100];
        snprintf(count, sizeof(count), "\n共显示 %d 条物品记录。\n\n\n", num1);
        strcat(result, count);
    }
    fclose(f2);
    LeaveCriticalSection(&csFile);
    return result;
}

char* search_records(int field, const char* keyword) {
    static char result[BUFFER_SIZE * 5];
    strcpy(result, "打开成功!!!\n");
    EnterCriticalSection(&csFile);
    FILE* f2 = fopen(g_csv_path, "r");
    if (f2 == NULL) {
        LeaveCriticalSection(&csFile);
        return "ERROR|文件打开失败";
    }
    char line[256];
    int num2 = 0;
    char header[] = "\n========================== 搜索结果 ==========================\n       名称       序号       规格         厂家         类型\n";
    strcat(result, header);
    fgets(line, sizeof(line), f2);
    while (fgets(line, sizeof(line), f2)) {
        line[strcspn(line, "\n")] = 0;
        char* name = strtok(line, ",");
        char* id = strtok(NULL, ",");
        char* size = strtok(NULL, ",");
        char* from = strtok(NULL, ",");
        char* type = strtok(NULL, ",");
        if (!name || !id || !size || !from || !type) continue;
        char* select = NULL;
        switch (field) {
        case 1: select = name; break;
        case 2: select = id;   break;
        case 3: select = size; break;
        case 4: select = from; break;
        case 5: select = type; break;
        }
        if (strstr(select, keyword)) {
            char record[256];
            snprintf(record, sizeof(record), "%-15s | %-5s | %-10s | %-10s | %-10s\n",
                name, id, size, from, type);
            strcat(result, record);
            num2++;
        }
    }
    if (num2 == 0) {
        char msg[100];
        snprintf(msg, sizeof(msg), "未找到包含关键词\"%s\"的物品。\n\n\n", keyword);
        strcat(result, msg);
    }
    else {
        char msg[100];
        snprintf(msg, sizeof(msg), "\n共找到 %d 条匹配记录。\n\n\n", num2);
        strcat(result, msg);
    }
    fclose(f2);
    LeaveCriticalSection(&csFile);
    return result;
}

static int get_max_id(void) {
    EnterCriticalSection(&csFile);
    FILE* fp = fopen(g_csv_path, "r");
    if (!fp) {
        LeaveCriticalSection(&csFile);
        return 0;
    }
    char line[512];
    int maxid = 0;
    fgets(line, sizeof(line), fp);
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\n")] = 0;
        char* name = strtok(line, ",");
        char* id = strtok(NULL, ",");
        if (id) {
            int tmp = atoi(id);//atoi将字符串转换为整数
            if (tmp > maxid) maxid = tmp;
        }
    }
    fclose(fp);
    LeaveCriticalSection(&csFile);
    return maxid;
}

char* add_new_record(const char* name, const char* size, const char* from, const char* type) {
    G head = { "名称","序号","大小","厂家","类型" };
    init_csv(head);
    int maxID = get_max_id();
    int newID = maxID + 1;
    G data;
    strncpy(data.name, name, sizeof(data.name) - 1);
    data.name[sizeof(data.name) - 1] = '\0';
    sprintf(data.id, "%d", newID);
    strncpy(data.size, size, sizeof(data.size) - 1);
    data.size[sizeof(data.size) - 1] = '\0';
    strncpy(data.from, from, sizeof(data.from) - 1);
    data.from[sizeof(data.from) - 1] = '\0';
    strncpy(data.type, type, sizeof(data.type) - 1);
    data.type[sizeof(data.type) - 1] = '\0';
    add_csv(data);
    static char result[256];
    snprintf(result, sizeof(result), "SUCCESS\n添加成功!!!\n目前已存储物品个数 = %d\n\n\n", newID);
    return result;
}

// 新增：根据序号删除记录
char* delete_record_by_id(const char* id_str, const char* pwd_input) {
    // 验证二级密码
    if (strcmp(pwd_input, PASSWORD2) != 0) {
        return "ERROR|二级密码错误！";
    }

    int target_id = atoi(id_str);
    if (target_id <= 0) {
        return "ERROR|无效的序号";
    }

    EnterCriticalSection(&csFile);
    FILE* fp = fopen(g_csv_path, "r");
    if (!fp) {
        LeaveCriticalSection(&csFile);
        return "ERROR|文件打开失败";
    }

    // 读取所有记录到内存
    G* records = (G*)malloc(sizeof(G) * 1000); // 假设最多1000条
    int num3 = 0;
    char line[512];

    fgets(line, sizeof(line), fp); // 跳过表头

    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\n")] = 0;
        char* name = strtok(line, ",");
        char* id = strtok(NULL, ",");
        char* size = strtok(NULL, ",");
        char* from = strtok(NULL, ",");
        char* type = strtok(NULL, ",");

        if (name && id && size && from && type) {
            if (atoi(id) != target_id) { // 只保留不删除的记录
                strncpy(records[num3].name, name, sizeof(records[num3].name) - 1);
                strncpy(records[num3].id, id, sizeof(records[num3].id) - 1);
                strncpy(records[num3].size, size, sizeof(records[num3].size) - 1);
                strncpy(records[num3].from, from, sizeof(records[num3].from) - 1);
                strncpy(records[num3].type, type, sizeof(records[num3].type) - 1);
                num3++;
            }
        }
    }
    fclose(fp);

    // 重写文件，重新排序ID
    FILE* f2 = fopen(g_csv_path, "w");
    if (!f2) {
        free(records);
        LeaveCriticalSection(&csFile);
        return "ERROR|文件写入失败";
    }

    // 写入表头
    fprintf(f2, "名称,序号,规格,厂家,类型\n");

    // 重新写入数据，ID从1开始连续编号
    for (int i = 0; i < num3; i++) {
        char new_id[20];
        sprintf(new_id, "%d", i + 1);
        fprintf(f2, "%s,%s,%s,%s,%s\n",
            records[i].name, new_id, records[i].size, records[i].from, records[i].type);
    }

    fclose(f2);
    free(records);
    LeaveCriticalSection(&csFile);

    static char result[256];
    snprintf(result, sizeof(result), "SUCCESS\n删除成功！\n删除后剩余 %d 条记录\n\n\n", num3);
    return result;
}

// 命令处理函数（包含DELETE和VERIFY_PWD2）
char* process_command(const char* cmd) {
    char cmd_copy[BUFFER_SIZE];
    strncpy(cmd_copy, cmd, sizeof(cmd_copy) - 1);
    cmd_copy[sizeof(cmd_copy) - 1] = '\0';
    cmd_copy[strcspn(cmd_copy, "\r\n")] = 0;

    char* command = strtok(cmd_copy, "|");
    if (command == NULL) return "ERROR|无效命令格式";

    if (strcmp(command, "SHOW_ALL") == 0) {
        return get_all_records();
    }
    else if (strcmp(command, "SEARCH") == 0) {
        char* field_str = strtok(NULL, "|");
        char* keyword = strtok(NULL, "|");
        if (field_str == NULL || keyword == NULL) return "ERROR|参数不足";
        int field = atoi(field_str);
        return search_records(field, keyword);
    }
    else if (strcmp(command, "VERIFY_PWD") == 0) {
        char* pwd = strtok(NULL, "|");
        if (pwd == NULL) return "ERROR|缺少密码";
        if (strcmp(pwd, PASSWORD) == 0) {
            return "SUCCESS|验证通过";
        }
        else {
            return "ERROR|密码错误！";
        }
    }
    else if (strcmp(command, "VERIFY_PWD2") == 0) {
        char* pwd = strtok(NULL, "|");
        if (pwd == NULL) return "ERROR|缺少密码";
        if (strcmp(pwd, PASSWORD2) == 0) {
            return "SUCCESS|验证通过";
        }
        else {
            return "ERROR|密码错误！";
        }
    }
    else if (strcmp(command, "ADD") == 0) {
        char* name = strtok(NULL, "|");
        char* size = strtok(NULL, "|");
        char* from = strtok(NULL, "|");
        char* type = strtok(NULL, "|");
        char* pwd = strtok(NULL, "|");

        if (name == NULL || size == NULL || from == NULL || type == NULL || pwd == NULL) {
            return "ERROR|参数不足";
        }

        if (strcmp(pwd, PASSWORD) != 0) {
            return "ERROR|密码错误！";
        }

        return add_new_record(name, size, from, type);
    }
    else if (strcmp(command, "DELETE") == 0) {
        char* id = strtok(NULL, "|");
        char* pwd = strtok(NULL, "|");

        if (id == NULL || pwd == NULL) {
            return "ERROR|参数不足";
        }

        return delete_record_by_id(id, pwd);
    }
    else if (strcmp(command, "EXIT") == 0) {
        return "SUCCESS|BYE";
    }
    else {
        return "ERROR|未知命令";
    }
}

DWORD WINAPI client_thread(LPVOID param) {
    SOCKET clientSocket = (SOCKET)param;
    char buffer[BUFFER_SIZE];
    while (1) {
        int bytesReceived = recv(clientSocket, buffer, BUFFER_SIZE - 1, 0);
        if (bytesReceived <= 0) break;
        buffer[bytesReceived] = '\0';
        char* response = process_command(buffer);
        send(clientSocket, response, strlen(response), 0);
        if (strstr(response, "BYE")) break;
    }
    closesocket(clientSocket);
    return 0;
}

void set_auto_run(void)
{
    HKEY hKey;
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);  // 获取本程序完整路径
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS)// 打开注册表
    {
        RegSetValueExA(hKey, "MyGoodsSystem", 0, REG_SZ, (BYTE*)exePath, strlen(exePath) + 1);
        RegCloseKey(hKey);
        // printf("已设置开机自启\n");  // 调试用，可删除
    }
}

int main()
{
    ShowWindow(GetConsoleWindow(), SW_HIDE);//隐藏黑窗口
    set_auto_run();

    build_paths();
    InitializeCriticalSection(&csFile);
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("WSAStartup失败\n");
        DeleteCriticalSection(&csFile);
        return -1;
    }
    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        printf("创建socket失败: %d\n", WSAGetLastError());
        WSACleanup();
        DeleteCriticalSection(&csFile);
        return -1;
    }
    struct sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(PORT);
    if (bind(listenSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        printf("绑定失败: %d\n", WSAGetLastError());
        closesocket(listenSocket);
        WSACleanup();
        DeleteCriticalSection(&csFile);
        return -1;
    }
    if (listen(listenSocket, 5) == SOCKET_ERROR) {
        printf("监听失败: %d\n", WSAGetLastError());
        closesocket(listenSocket);
        WSACleanup();
        DeleteCriticalSection(&csFile);
        return -1;
    }
    printf("===========================================\n");
    printf("  物品登记系统服务器已启动\n");
    printf("  监听端口: %d\n", PORT);
    /*printf("  CSV文件路径: %s\n", g_csv_path);*/
    printf("===========================================\n");
    printf("等待客户端连接...\n\n");
    while (1) {
        struct sockaddr_in clientAddr;
        int clientAddrLen = sizeof(clientAddr);
        SOCKET clientSocket = accept(listenSocket, (struct sockaddr*)&clientAddr, &clientAddrLen);
        if (clientSocket == INVALID_SOCKET) {
            printf("接受连接失败: %d\n", WSAGetLastError());
            continue;
        }
        char clientIP[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, clientIP, INET_ADDRSTRLEN);
        printf("客户端连接: %s:%d\n", clientIP, ntohs(clientAddr.sin_port));
        HANDLE hThread = CreateThread(NULL, 0, client_thread, (LPVOID)clientSocket, 0, NULL);
        if (hThread == NULL) {
            printf("创建线程失败\n");
            closesocket(clientSocket);
        }
        else {
            CloseHandle(hThread);
        }
    }
    closesocket(listenSocket);
    WSACleanup();
    DeleteCriticalSection(&csFile);
    return 0;
}