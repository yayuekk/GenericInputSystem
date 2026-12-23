# GenericInputSystem 输入绑定设计草案

## 目标与范围

第一期面向 AStrategyPlayerController 的 Enhanced Input。保留现有 Input Action、触发器、鼠标与触屏 IMC，以及业务逻辑。UMG 按钮可在后续通过独立适配器调用同一业务命令。本文接口均为拟议接口。

## 业务组件的写法

每个功能继承 UGenericInputFeatureComponent，在默认属性指定 Profile。在组件成员函数中注册，基类自动使用当前组件作为接收者并持有绑定句柄。

```cpp
void USelectionInputComponent::RegisterInputs()
{
    Bind(ESelectionInput::Click, &ThisClass::SelectClick);
    Bind(ESelectionInput::Hold, &ThisClass::HandleHold);
}

void USelectionInputComponent::HandleHold(const FGenericInputEvent& Event)
{
    switch (Event.Phase)
    {
    case ETriggerEvent::Started:   BeginBox(); break;
    case ETriggerEvent::Triggered: UpdateBox(Event.Value); break;
    case ETriggerEvent::Completed: CommitBox(); break;
    case ETriggerEvent::Canceled:  AbortBox(); break;
    default: break;
    }
}
```

- 支持无参、const FInputActionValue& 和 const FGenericInputEvent& 三种成员函数。前两种只绑定配置中的单一阶段。多阶段回调接收 Phase、Value 和取消原因。提供 BindPhase 让旧代码逐个复用现有函数。
- 首次迁移仍将 Completed 和 Canceled 转给原 SelectHoldCompleted，验证行为一致后再决定是否拆分。示例展示拆分后的语义。组件强制退出只清理临时状态，禁止提交选择或下达命令。
- 枚举由游戏或各 Game Feature 声明为 UENUM，插件不引用项目类型。模板通过 StaticEnum 获取类型，运行时键为枚举类型与枚举值。使用弱对象委托，避免字符串反射调用。

## 配置与分发

UGenericInputProfile 是数据资产。每份选择一个枚举类型，行保存枚举项名、Input Action、阶段集合。编辑器按该枚举显示下拉列表，加载时解析为运行时键。校验失效枚举项、空动作、空阶段、重复键及回调签名。枚举重命名需迁移配置。

| 枚举项 | 复用的动作引用 | 阶段 |
| --- | --- | --- |
| Camera.Move | MoveCameraAction | Triggered |
| Selection.Click | SelectClickAction | Completed |
| Selection.Hold | SelectHoldAction | Started、Triggered、Completed、Canceled |

UGenericInputRouterComponent 常驻本地 PlayerController。按 Input Action 和阶段建立底层绑定，保存 Enhanced Input 句柄。默认每个动作阶段只允许一个活跃消费者，冲突报告双方组件并拒绝新注册。最后一个订阅释放时按句柄解绑。IMC 优先级只用于按键映射。不同动作共用物理按键时由 IMC 消费设置和互斥模式处理。

## Game Feature 生命周期

1. 项目接入 GameFeatures、ModularGameplay。当前控制器直接继承 APlayerController，需显式注册为组件接收者并在结束时注销。路由器作为默认子对象。SetupInputComponent 在 Super 后通知路由器输入组件就绪。
2. Game Feature Data 用 Add Components 给策略控制器添加选择、交互等组件。功能组件只在本地玩家和 EnhancedInputComponent 均就绪时激活。组件先到则等待通知，后到则立即查询。重复通知不重复绑定。输入组件替换时先释放旧绑定再重建。
3. 第一期公共鼠标和触屏 IMC 仍由控制器管理。功能专属 IMC 由路由器按本地玩家和资产引用计数，同一资产要求优先级一致。禁止接管外部已管理的 IMC。
4. 组件停用、注销或销毁时统一执行幂等释放。先停止接收事件，再对进行中的动作执行一次清理，释放订阅、专属 IMC 和等待通知。正常结束后不再补发取消。回调内卸载时立即标记失效，延迟到分发结束再修改底层绑定。

## 可选 StateTree

第二期由项目侧状态树管理 Normal、Building、Targeting 等互斥模式。进入状态取得输入组激活句柄，退出释放。组件可用且模式允许时绑定。功能卸载使相关句柄失效，通知状态树回到可用模式。相机可作为常驻组。

示例：进入建造模式暂停选择组，启用建造组，左键确认，右键取消。退出恢复选择。只将确认、取消等离散意图发给状态树，镜头移动和框选更新直接处理。核心模块无需依赖 StateTree。

## 验收顺序

1. 先迁移 Click 和 Hold，比较鼠标及触屏下原有阶段顺序、回调次数和选择结果。
2. 测试先加载功能、后创建玩家及相反顺序。重复加载卸载十次，单击仍只回调一次，卸载后无回调。
3. 框选中卸载时清除框线且不提交，替换 InputComponent 后旧组件不响应。共享 IMC 在最后一个使用者退出后释放。分屏玩家互不影响，专用服务器无本地绑定。
4. 加入第二种互斥玩法后验证状态切换，同一次按下不得跨模式重复提交。
