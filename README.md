# GenericInputSystem

This is a UE5 general-purpose enhanced input system

## 使用说明

适用于本项目的 UE 5.9。设计草案中的类名和行为以此文及源码为准。策略控制器已经创建 Router 并通知输入组件就绪。原有 SetupInputComponent 绑定仍然有效，迁移同一动作时应同步移除旧绑定。

## 蓝图配置

1. 创建蓝图枚举，或在游戏模块声明 UENUM(BlueprintType)。创建 Data Asset，类型选择 GenericInputProfile。蓝图枚举设在 Input Enum，Native Enum Path 留 None。C++ 枚举使用 Native Enum Path 选择 /Script/模块名.枚举名。
2. 添加 Sets，例如键鼠和触屏各一项。先在项目 Gameplay Tags 设置中定义所需的设备和输入组标签。每套填 Set Tag，并在 Maps 中添加 IMC 和 Priority。
3. 点击 Sync Enum Rows，保存。重复同步会补齐缺少的行，保留已有 Action。删除或改名后手动清理旧行。蓝图枚举使用内部 ID，显示名称可在枚举资产中核对。
4. 为每行指定 Action 和 Phases。普通按钮使用 Started，连续轴使用 Triggered，拖拽同时选择 Started、Triggered、Completed、Canceled。每套中的同一 ID 应保持相同值类型，用 Modifier 统一单位。
5. 蓝图继承 GenericInputFeatureComponent，在 Class Defaults 设置 Input Profile，编译。事件图右键添加 Generic Input Event，在节点 Details 选择 Input ID。拆分 Event 结构读取 ID、Phase、Value、Elapsed、Triggered Time、Forced。每个 ID 只创建一个节点。也可以实现统一事件 On Generic Input 处理未单独绑定的 ID。
6. 将蓝图组件添加到策略控制器，或用 Game Feature Data 的 Add Components 指向该控制器类和组件蓝图，勾选客户端。采用其中一种挂载方式。
7. 在本地控制器获取 GenericInputRouterComponent，调用 Select Input Set 传入设备标签。每个组件选择精确匹配的一套，否则回退到无标签套。未选择标签且没有无标签套时使用第一套。设备变化需要由项目通知。
8. 由 ST_PlayerInput 管理的六个输入组自动受模式控制。其他自定义组可以取消 Activate On Register，在 StateTree 添加 Activate Generic Input Group，Controller 绑定到本地控制器，Group 填相同标签。退出状态释放引用。Set Input Enabled 可以额外暂停某个组件。

## C++ 绑定

游戏模块依赖 GenericInputSystem，包含 GenericInput.h。组件继承 UGenericInputFeatureComponent，重写 RegisterInputs，蓝图子类指定对应 Profile。

```cpp
void UCameraFeature::RegisterInputs()
{
    Bind(ECameraInput::Move, &ThisClass::MoveCamera);
    Bind(ECameraInput::Reset, &ThisClass::ResetCamera);
}
```

支持 void()、void(const FInputActionValue&) 以及 void(const FGenericInputEvent&)。前两种每行只配置一个阶段。C++ 绑定优先于单独蓝图节点，最后回退到统一蓝图事件。长操作配置 Completed 和 Canceled 后，卸载或换套会对尚未结束的操作发送 Forced 取消，业务应清理临时状态。

## 运行约束

- 同一玩家内共享 IMC 使用相同优先级。外部已添加的 IMC 仍由外部负责释放。
- 同一 Action 的同一阶段只允许一个插件消费者。冲突记录错误并跳过后注册项。冲突解除后需要重新激活被跳过的组件。不同 Action 使用相同物理按键时由 IMC 和输入消费设置决定响应。
- Router 在 BeginPlay 注册 Game Framework 接收者。其他控制器若已经自行注册，应统一接收者所有权，避免重复注册。
- 编辑器自动化用例 GenericInput.ProfileAndEvent 验证数据同步与蓝图事件签名。实际输入、动态卸载、分屏和状态切换需在 PIE 使用业务资产验证。

## 策略地图的输入状态树

打开 /Game/Variant_Strategy/LVL_Strategy。项目默认地图使用另一套控制器。策略控制器的 Player Input Tree 在本地玩家 BeginPlay 时加载 /GenericInputSystem/ST_PlayerInput。可在内容浏览器开启显示插件内容后编辑。默认进入 Normal，五种模式间可直接切换。

| 模式 | Profile.Group | 原有策略控制器响应 |
| --- | --- | --- |
| Normal | Input.Group.Selection、Input.Group.Interaction | 选择、交互、触屏、相机 |
| Building | Input.Group.Building | 相机 |
| Targeting | Input.Group.Targeting | 相机 |
| Formation | Input.Group.Formation | 相机 |
| UI | Input.Group.UI | 暂停场景操作和相机 |

### 蓝图接入示例

1. 建造输入组件使用 Group 为 Input.Group.Building 的 Profile，配置确认和取消操作。由 Game Feature 的 Add Components 挂载到策略 PlayerController。不要同时在控制器和功能插件中重复挂载。
2. 从控制器取得 Player Input Tree，在建造按钮点击事件调用 Request Input Mode，Mode 选择 Building。没有注册且启用的对应组件时返回 false。已有请求等待处理时也返回 false。
3. 状态树收到 Input.Mode.Building 后执行 Enter Generic Input Mode。离开旧状态会解除旧组，停止长按并发出已配置的取消事件。进入新状态绑定新组。通过 On Mode Changed 更新界面，通过 Get Input Mode 查询已进入的模式。请求成功表示事件已提交，实际切换在状态树更新时发生。
4. 确认操作完成或用户取消时调用 Cancel Input Mode。若最后一个建造组件被卸载、注销或禁用，状态树自动请求 Normal。多个同组组件共存时，保留仍可用的组件。
5. UI 组只控制输入分发。控件的创建、鼠标焦点和业务确认由对应的功能组件负责。未配置业务组件时不会自动进入空模式。

保留组由模式独占。不要用 Acquire Group 或 Activate Generic Input Group 强制启用这些组。自定义常驻组和额外任务组仍可使用原来的引用计数。更换默认树时保留各 Input.Mode.* 事件转移和每个叶状态的 Enter Generic Input Mode 任务。

