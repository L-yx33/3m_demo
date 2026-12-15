# engine-patches —— 对 cocos2d-x 3.17.2 引擎源码的补丁（记录）

引擎源码在仓库外（通过 `COCOS2DX_ROOT` 引入），所以对引擎的修改以 `.patch` 形式存在这里。

## 0001-label-system-font-texture-cache.patch —— **未采用（实测无收益，已回退）**

- **想法**：`Label::createSpriteForSystemFont` 每次新建 `Texture2D -> initWithString()`，
  Win32 上会走 GDI `DrawTextW` 重栅格化 + `glTexImage2D` 上传；
  给「文本 + 字体 + 字号 + 颜色 + 对齐/尺寸/换行」做键的 `Texture2D` 缓存（上限 128）。
- **实测数据**（`M3_BENCH=1`，同一台机器，300 次 `Label::createWithSystemFont`，Debug）：

  | 场景 | 原版引擎 | 打完补丁 |
  |---|---|---|
  | 同一文本反复创建（缓存命中） | 4.80 ms（0.016 ms/op） | 5.53 ms（0.018 ms/op） |
  | 每次不同文本（缓存不命中） | 5.09 ms（0.017 ms/op） | 5.46 ms（0.018 ms/op） |

- **结论**：没有收益（甚至略慢，缓存 key 构造/查找抵消了省下的渲染）。
  说明这条路径的开销主要在 `Label` 对象自身构造，而非 GDI 栅格化/纹理上传。
  **已回退，引擎源码保持原版**；保留补丁文件和 benchmark 以便复查。
- 教训：先测再改；「看起来该慢」的地方数据说不是热点。

## 如何应用 / 回退补丁（如果以后需要）

```powershell
# 在引擎目录（仓库外，COCOS2DX_ROOT）执行：
cd <cocos2d-x-3.17.2 目录>
git apply -p1 <repo>/engine-patches/0001-label-system-font-texture-cache.patch
cmake --build <repo>/build --config Debug --target match3_demo
# 回退：
git apply -p1 -R <repo>/engine-patches/0001-label-system-font-texture-cache.patch
```

注：引擎源码目录不是 git 仓库，`git apply` 只用于打/拆补丁（不是提交）。
