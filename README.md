# RM_Task

黄天宇RM梯队任务工程

## 目录结构

```text
RM_Task
├── task1                # 任务一
│   └──freeRTOS LED      #freeRTOS周期任务，控制单个LED以1s的周期定期亮灭
│   └──freeRTOS LED2     #freeRTOS周期任务，控制两个LED以不同周期定期亮灭
│   └──freeRTOS LED_UART #freeRTOS周期任务，用串口反馈LED亮灭周期并在vofa+上显示
│   └──freeRTOS Transmit #freeRTOS事件任务，用vofa发送数据包，完成解包处理等并返回有效数据
├── task2                # 任务二
└── README.md            # 仓库说明
```
