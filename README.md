# BedrockLegacy · 基岩版生电与机制修复

为 **Windows x64 基岩版 26.60 + LeviLamina** 提供 41 个内置开关。用杜鹃花丛搭刷怪塔，让潜影贝顶起药水箭，或让沙子穿过末地门后继续下落。单人世界和专用服务器都可以按装置选用。

**[下载页](https://github.com/assercre/BedrockLegacy/releases)** · [使用指南](GUIDE.md) · [装置图解](装置核对.md) · [测试记录](验证记录.md) · [反馈 Bug](https://github.com/assercre/BedrockLegacy/issues/new?template=bug.yml) · [许愿旧特性](https://github.com/assercre/BedrockLegacy/issues/new?template=feature.yml)

## 魔法开关

方块实体魔法由 [FeixiangTMC / FixBlockActorMagic](https://github.com/FeixiangTMC/FixBlockActorMagic) 提供，**需在客户端单独安装**。[下载插件](https://github.com/FeixiangTMC/FixBlockActorMagic/releases) · [安装说明](GUIDE.md#魔法开关) · [面板预览](docs/magic.png)

在开始界面按 **F7 → 魔法开关**，选择是否加载插件，完全重启游戏后生效。内置预设不会改变这项选择。

## 特性恢复 · 32 项

| 游戏内分组 | 可以做什么 |
| --- | --- |
| **刷怪与袭击** · 6 | 西北角集群刷怪、弱光刷怪、河流溺尸成群生成、僵尸猪灵出生即可穿门。击杀队长获取不祥之兆和进村立即触发袭击可分开设置。 |
| **生物与碰撞箱** · 5 | 普通和盛开的杜鹃花丛分别用于雪片式挤压。还可让潜影贝原地受挤压、恢复幼年僵尸旧碰撞箱、用双药水制作不死生物。 |
| **传送门与折跃门** · 7 | 末地门刷沙、折跃门刷沙和折跃门刷方块分别控制。支持恶魂火球与凋灵之首穿门、非玩家实体建门、生物骑士穿传送门或折跃门。 |
| **交易与兑换** · 2 | 多次治愈村民叠加折扣，用鹦鹉螺壳换下溺尸手中的三叉戟。 |
| **药箭与击杀** · 4 | 伤害箭和治疗箭仅在药效直接击杀时直穿留箭。潜影贝可反复顶箭。营火能点燃实体、烧车和清理经验球，保留掉落物。 |
| **红石与附魔书** · 4 | 分别控制海晶灯和信标导电，手持时运书采收，使用火焰附加书点燃营火、蜡烛或 TNT。 |
| **特殊装置与容器** · 2 | 海泡菜顶掉方块、潜影盒嵌套。 |
| **凋灵** · 2 | 将受击后的破块延迟和受击间隔分别设为 10 游戏刻。 |

## 本体修改与问题修复

| 栏目 | 功能 |
| --- | --- |
| **本体修改** · 4 | 玩家模拟范围外一圈可继续运转漏斗和流水，传送门与末影珍珠可短时加载区块。下界顶层可以建造到 Y=319。 缩短普通生物死亡动画，让敌对生物对其他实体造成的伤害也随难度变化。 |
| **问题修复** · 5 | 进末地门前结算岩浆伤害，基础掉落为零时仍计算抢夺。树场可分别保护大橡树下的泥土、大丛林木侧枝路径上的方块，并修正红树根部生长。 |

<details>
<summary>查看设置面板预览和默认开启的 11 项</summary>

![特性恢复面板绘制预览](docs/title.png)

[特性恢复下半页](docs/more.png) · [本体修改](docs/gameplay.png) · [问题修复](docs/fixes.png)

默认开启西北角集群刷怪、僵尸猪灵出生即可穿门、两种杜鹃花丛挤压、两种药箭秒杀留箭、进村立即触发袭击、村民叠加折扣、鹦鹉螺壳换三叉戟、营火点燃实体与烧经验、海晶灯导电。参见[默认配置](config.example.json)。

</details>

按 **Ctrl+F** 输入英文配置键或拼音首字母，跨分类查找开关。支持[只看开启与搜索](docs/search.png)及[配置预设](docs/presets.png)。

## 安装与设置

先备份世界，关闭游戏或停服，将对应压缩包里的 `mods` 合并到实例根目录。升级时保留原有 `config` 目录。手机和未安装加载器的原版游戏不能直接导入 DLL。

| 使用场景 | 下载页选包 | 如何启用 |
| --- | --- | --- |
| 单人或本机主持联机 | [client](https://github.com/assercre/BedrockLegacy/releases) · 游戏 1.26.60.5 / LeviLamina 26.60.14 | 开始界面按 **F7** → 额外设置 → 保存并返回，再进入世界。本机主持的世界共用配置。 |
| Windows 专用服 | [server](https://github.com/assercre/BedrockLegacy/releases) · BDS 1.26.60.6 / LeviLamina 26.60.7 | 首次启动后停服，编辑 `mods/BedrockLegacy/config/config.json`，保存并重启。 |

> **请先用存档副本试机。** 营火默认会烧毁矿车。折跃门刷沙和刷方块同开时，下落的沙和红沙走刷沙路线，丢出的方块物品会投入抽奖。海泡菜可替换容器，使用前请清空物品。

## 社区与鸣谢

欢迎[提交问题或想恢复的机制](https://github.com/assercre/BedrockLegacy/issues/new/choose)。请尽量写明可用版本、失效版本、装置摆法、触发顺序和实际结果。有视频时间点、截图或可公开的源码也欢迎附上。

**特别鸣谢 [离殇之枫](https://space.bilibili.com/565837815)** 分享药水箭、潜影贝、折跃门刷沙和海泡菜的演示与测试。感谢橘猫sama、时之飞翔、Naytia_帕芙洛、orange_31、8848yyds、圣冰草及参与研究和制作的伙伴。

<details>
<summary>查看参考作品与完整鸣谢</summary>

感谢 **[离殇之枫](https://space.bilibili.com/565837815)** 把装置的工作过程和版本变化都记录下来。我们对照[药水箭直穿演示](https://www.bilibili.com/video/BV1wT8gzWETh/?t=56)、[26.40.26 的判定变化](https://www.bilibili.com/video/BV14VjF6HE54/)和[26.40.30 的失效记录](https://www.bilibili.com/video/BV1AqMe6sENb/)，把直穿条件限定为药效直接击杀。这个区别决定了同一支箭能否继续命中下一个目标。

[三维度史莱姆农场约 3 分 04 秒的演示](https://www.bilibili.com/video/BV1qVJdzSEdm/?t=184)、[平台下方的潜影贝装置](https://www.bilibili.com/video/BV1uupXzqEaN/)和[固定贝壳状态的实验](https://www.bilibili.com/video/BV1JXYQzyEK4/)帮助我们确认，顶起药水箭的是伸出平台的潜影贝碰撞箱。也感谢他分享的[折跃门刷沙问题分析](https://www.bilibili.com/video/BV1ao4y1e74Z/)和[海泡菜装置演示](https://www.bilibili.com/video/BV1xQZ7Y5Edj/)，为复测区块加载、投沙距离和放置位置提供了参照。

感谢以下 UP 主公开装置、测试过程和原理。点击名字可以访问作者主页。

| UP 主 | 参考作品 |
| --- | --- |
| [橘猫sama](https://space.bilibili.com/37691488) | [1.21 刷怪机制变化与刷怪塔测试](https://www.bilibili.com/video/BV1nr42157tc/) |
| [时之飞翔](https://space.bilibili.com/1048151970) | [破基岩机搭建教程](https://www.bilibili.com/video/BV1pbXWBKEgx/) · [旧版本特殊方块获取教程](https://www.bilibili.com/video/BV1TURkYkEve/) |
| [Naytia_帕芙洛](https://space.bilibili.com/3546590734190596) | [活塞与移动空气装置](https://www.bilibili.com/video/BV1XnKxzxEjc/) · [简易破基岩装置](https://www.bilibili.com/video/BV1UeMMz6EAG/) · [方块机制图文](https://space.bilibili.com/3546590734190596/upload/opus) |
| [orange_31](https://space.bilibili.com/59195484) | [旧版折跃门获取特殊方块](https://www.bilibili.com/video/BV1h54y1U7EZ/) |
| [8848yyds](https://space.bilibili.com/1025024028) | [单区块堆积器与无限方块](https://www.bilibili.com/video/BV1DsKtzhE1E/) · [无限方块原理图文](https://www.bilibili.com/opus/1058855308469731378) |
| [圣冰草](https://space.bilibili.com/214663606) | [双药水制作不死生物](https://www.bilibili.com/video/BV1g34y1d7Wk/) |

也感谢作品署名和简介中提到的参与者。**angel丶抱** 与 **orange_31** 共同制作了三维度史莱姆农场。药水箭演示的简介还提到了 **Old Rasty** 的视频，以及 **AlanSchezar** 和 **羽成awa** 的分享与讨论。移动空气装置由 **8848yyds**、**[panda4994万岁](https://space.bilibili.com/167429424)** 和 **离殇之枫** 参与设计，**时之飞翔** 参与视频制作。**[x小嘉嘉_](https://space.bilibili.com/3546760827898022)** 参与了简易破基岩装置的制作。

以上鸣谢针对原作公开的演示、设计和研究。本项目的兼容实现和测试结果由项目维护者负责。完整署名以原投稿页为准。

</details>
