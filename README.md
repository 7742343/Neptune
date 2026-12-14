# Neptune1111D 本地重建源码：集中修复188

独立可构建C++工程，不是原EXE加载器。去除账号、授权、原服务器及远程心跳依赖，保留本地业务。未声称逐字恢复原作者工程或所有功能已完成实机等价验收。

## 集中修复

1. 主scatter混合读取游戏用户地址和键盘/鼠标/EPROCESS内核地址时，使用正确的内核可读selector；原PID身份不变。
2. 原28F078由验签成功的授权响应递增。此前删除生产者却残留其进度检查；本地Owner现明确关闭这一项，不再由远程计数停滞生成全按下键盘状态。真实读取长度、目标退出标志和通讯异常处理保留，不伪造计数/心跳/就绪。

未修改DLL、UI、游戏偏移和目录策略。运行更新包只有EXE，保留现有runtime、双转leechcore.dll、god.dll及用户配置；无需桌面路径。

## 内部验收

实际内2运行最终安装EXE，原LC/VMM加既有只读快照和明确的游戏API字节输入。660秒以上持续active、窗口响应/绘制/正常关闭、退出后重新选择、一次名称短读恢复、持续短读正确失败且窗口不消失均通过。实际Owner220项、帧消费者/几何清理、目标选择25场景、会话43项、退出68项及原外设模块差分通过。

这不是实体双转DMA或真实游戏通过。测试的两个缺失长代码窗口摘要只在测试里明确替代，生产校验常量未改；未声明的业务地址仍失败。真实游戏正向输入、全部本地业务等价及type24选择仍未完全闭合。

## 构建

```powershell
& 'C:\Program Files\PowerShell\7\pwsh.exe' -NoProfile -File .\Build-Local.ps1 -ToolchainBin '<installed WinLibs bin>' -OriginalRuntime '<runtime directory>' -BuildDirectory '<new build folder>' -InstallDirectory '<new output folder>' -Jobs 3
```

require_remote_progress的默认值只保留独立原模块差分参照；实际本地application::Owner固定关闭，不是用户配置开关，也不恢复任何服务器请求。
