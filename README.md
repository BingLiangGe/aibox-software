# ai-box-ax650

#### 介绍
ai-box-ax650是基于AX650芯片打造的AI盒子相关项目，提供通过网页远程访问界面功能。

#### 软件架构
软件架构说明

export PATH="/usr/local/ARM-toolchain/aarch64-none-linux-gnu-10.3/bin:$PATH"

#### 安装教程

1.  安装基础依赖：sudo apt install make gcc g++
2.  配置ARM工具链：更改build.sh中的export PATH="/usr/local/ARM-toolchain/aarch64-none-linux-gnu-10.3/bin:$PATH"为主机的ARM工具链路径
3.  编译项目：./build.sh

#### 使用说明

1.  package包：将~/aibox-software/package/aibox/opt/aibox文件通过工具写入设备
2.  部署服务器： ./sigserver 
2.ipv6和ipv4的兼容性  
3.  运行aibox:  ./run.sh
4.  网页访问：http://192.168.0.243:8090（更换为板子的ip地址，端口为8090）

#### 参与贡献

1.  Fork 本仓库
2.  新建 Feat_xxx 分支
3.  提交代码
4.  新建 Pull Request



#### 特技

1.  使用 Readme\_XXX.md 来支持不同的语言，例如 Readme\_en.md, Readme\_zh.md
2.  Gitee 官方博客 [blog.gitee.com](https://blog.gitee.com)
3.  你可以 [https://gitee.com/explore](https://gitee.com/explore) 这个地址来了解 Gitee 上的优秀开源项目
4.  [GVP](https://gitee.com/gvp) 全称是 Gitee 最有价值开源项目，是综合评定出的优秀开源项目
5.  Gitee 官方提供的使用手册 [https://gitee.com/help](https://gitee.com/help)
6.  Gitee 封面人物是一档用来展示 Gitee 会员风采的栏目 [https://gitee.com/gitee-stars/](https://gitee.com/gitee-stars/)
