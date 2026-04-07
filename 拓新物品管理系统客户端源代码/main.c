#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

#pragma comment(lib, "ws2_32.lib")

#define BUFFER_SIZE 4096
#define SERVER_IP "192.168.8.123"  // 修改为主机IPv4地址
#define SERVER_PORT 8888

static void input_password(char* buf, int maxLen) {
    int i = 0;
    char ch;
    printf("请输入密码（第二级操作）：");
    while ((ch = _getch()) != '\r' && i < maxLen - 1) {
        if (ch == '\b' && i > 0) {
            buf[--i] = '\0';
            printf("\b \b");
        }
        else {
            buf[i++] = ch;
            printf("*");
        }
    }
    buf[i] = '\0';
    printf("\n");
}

char* send_command(SOCKET sock, const char* command) {
    static char response[BUFFER_SIZE * 10];
    send(sock, command, strlen(command), 0);

    int totalReceived = 0;
    while (1) {
        int bytesReceived = recv(sock, response + totalReceived, BUFFER_SIZE, 0);
        if (bytesReceived <= 0) {
            break;
        }
        totalReceived += bytesReceived;
        response[totalReceived] = '\0';

        if (totalReceived > 0 && (totalReceived > 10 || (response[totalReceived - 1] == '\0'))) {
            break;
        }
    }
    return response;
}

// 5个功能菜单
int menu(void) {
    int select;
    printf("\n请选择以下数字(1-5)进行操作：\n");
    printf("1.显示所有已登记的物品\n");
    printf("2.搜索\n");
    printf("3.添加物品到登记系统\n");
    printf("4.删除物品\n");
    printf("5.退出\n");
    while (1) {
        if (scanf("%d", &select) == 1 && select >= 1 && select <= 5) {
            return select;
        }
        printf("输入错误，请重新输入\n");
    }
}

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("WSAStartup失败\n");
        return -1;
    }

    SOCKET clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (clientSocket == INVALID_SOCKET) {
        printf("创建socket失败: %d\n", WSAGetLastError());
        WSACleanup();
        return -1;
    }

    struct sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &serverAddr.sin_addr);

    printf("正在连接服务器 %s:%d...\n", SERVER_IP, SERVER_PORT);
    if (connect(clientSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        printf("连接服务器失败: %d\n", WSAGetLastError());
        closesocket(clientSocket);
        WSACleanup();
        return -1;
    }
    printf("连接成功！\n\n");

    printf("******************************************\n");
    printf("\t欢迎进入本公司物品登记系统\n");
    printf("******************************************\n");

    bool unlocked_add = false;    // 一级密码解锁状态（添加）
    bool unlocked_delete = false; // 二级密码解锁状态（删除）
    char pwd[32] = { 0 };
    char pwd2[32] = { 0 };

    while (1) {
        int choice = menu();

        if (choice == 1) {
            printf("\n1.显示所有已登记的物品\n");
            char* result = send_command(clientSocket, "SHOW_ALL");
            printf("%s", result);
        }
        else if (choice == 2) {
            printf("\n2.搜索\n");
            int field;
            char keyword[50];
            printf("请输入数字1-5，以选择要搜索的字段（1--名称 2--序号 3--规格 4--厂家 5--类型）：");
            scanf("%d", &field);
            if (field < 1 || field > 5) {
                printf("输入错误！\n");
                continue;
            }
            printf("请输入搜索关键词：");
            scanf("%s", keyword);

            char command[256];
            snprintf(command, sizeof(command), "SEARCH|%d|%s", field, keyword);
            char* result = send_command(clientSocket, command);
            printf("%s", result);
        }
        else if (choice == 3) {
            // 添加功能（一级密码）
            if (!unlocked_add) {
                printf("\n3.添加物品到登记系统（需一级密码）\n");

                // 循环验证一级密码
                while (1) {
                    input_password(pwd, sizeof(pwd));

                    char verify_cmd[100];
                    snprintf(verify_cmd, sizeof(verify_cmd), "VERIFY_PWD|%s", pwd);
                    char* verify_result = send_command(clientSocket, verify_cmd);

                    if (strncmp(verify_result, "SUCCESS", 7) == 0) {
                        printf("密码正确,请继续操作...\n");
                        unlocked_add = true;
                        break;
                    }
                    else {
                        printf("密码错误,请重新输入！\n");
                        memset(pwd, 0, sizeof(pwd));
                    }
                }
            }

            printf("\n请依次输入物品信息\n");
            printf("----------------------------\n");

            char name[50], size[50], from[50], type[50];
            printf("名称:"); scanf("%s", name);
            printf("规格:"); scanf("%s", size);
            printf("厂家:"); scanf("%s", from);
            printf("类型:"); scanf("%s", type);

            char command[256];
            snprintf(command, sizeof(command), "ADD|%s|%s|%s|%s|%s", name, size, from, type, pwd);
            char* result = send_command(clientSocket, command);

            if (strncmp(result, "SUCCESS", 7) == 0) {
                printf("%s", result + 8);
            }
            else {
                printf("错误: %s\n", result + 6);
            }
        }
        else if (choice == 4) {
            // 删除功能
            if (!unlocked_delete) {
                printf("\n4.删除物品（需二级密码）\n");

                // 循环验证二级密码
                while (1) {
                    input_password(pwd2, sizeof(pwd2));

                    char verify_cmd[100];
                    snprintf(verify_cmd, sizeof(verify_cmd), "VERIFY_PWD2|%s", pwd2);
                    char* verify_result = send_command(clientSocket, verify_cmd);

                    if (strncmp(verify_result, "SUCCESS", 7) == 0) {
                        printf("密码正确,请继续操作...\n");
                        unlocked_delete = true;  // 设置解锁状态
                        break;
                    }
                    else {
                        printf("密码错误,请重新输入！\n");
                        memset(pwd2, 0, sizeof(pwd2));
                    }
                }
            }
            else {
                printf("\n4.删除物品（二级密码已验证）\n");
            }

            // 输入序号
            printf("\n请输入要删除的物品序号：");
            char id_str[20];
            scanf("%s", id_str);

            // 确认删除
            printf("确定要删除序号 %s 的物品吗？(Y/N): ", id_str);
            char confirm[10];
            scanf("%s", confirm);

            if (confirm[0] == 'Y' || confirm[0] == 'y') {
                char command[256];
                snprintf(command, sizeof(command), "DELETE|%s|%s", id_str, pwd2);
                char* result = send_command(clientSocket, command);

                if (strncmp(result, "SUCCESS", 7) == 0) {
                    printf("%s", result + 8);
                }
                else {
                    printf("错误: %s\n", result + 6);
                }
            }
            else {
                printf("取消删除操作。\n");
            }
        }
        else if (choice == 5) {
            printf("\n物品登录系统即将退出，感谢使用！\n");
            send_command(clientSocket, "EXIT");
            break;
        }
    }

    closesocket(clientSocket);
    WSACleanup();
    return 0;
}