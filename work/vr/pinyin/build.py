"""Generate standalone offline dictionary using data files only. Run inside this folder."""
import hashlib, json, struct, tarfile, unicodedata
from pathlib import Path

def archive(name, sha):
    assert hashlib.sha256(Path(name).read_bytes()).hexdigest() == sha
    return tarfile.open(name)
p = archive('pypinyin.tar.gz','777702eddb51da64b32872c21690df48cbfbdacc1f0bb574881f589628e79a67')
j = archive('jieba.tar.gz','055ca12f62674fafed09427f176506079bc135638a14e23e25be909131928db2')
def get(n):
    return p.extractfile('pypinyin-0.56.0/'+n).read().decode('utf8')
def simple(s):
    s = unicodedata.normalize('NFD',s).replace('u\u0308','v')
    return ''.join(c for c in s if 'a'<=c<='z')
chars = {chr(int(k)):list(dict.fromkeys(map(simple,v.split(',')))) for k,v in json.loads(get('pypinyin/pinyin_dict.json')).items() if 0x4e00<=int(k)<=0x9fff}
phrases = json.loads(get('pypinyin/phrases_dict.json'))
freq = {}
for line in j.extractfile('jieba-0.42.1/jieba/dict.txt'):
    w,f,_ = line.decode('utf8').strip().split()
    if 1<=len(w)<=7 and all(c in chars for c in w): freq[w]=int(f)
rows = {}
def add(key,text,score):
    if key: rows[key,text]=max(score,rows.get((key,text),0))
def pron(w):
    if w in phrases: return ''.join(simple(s[0]) for s in phrases[w])
    return ''.join(chars[c][0] for c in w)
for c,readings in chars.items():
    for n,k in enumerate(readings):
        add(k,c,1+freq.get(c,0)//(1 if n==0 else 30))
for w in sorted(freq,key=freq.get,reverse=True)[:104000]:
    if len(w)>1: add(pron(w),w,freq[w])
for i,w in enumerate("""你好 中国 应用 商店 应用商店 安卓 安卓应用 你好世界 大家好 你好吗 我爱你 微信 百度 搜索 谷歌 浏览器 下载 安装 卸载 更新 输入法 拼音 汉字 中文 简体中文 语言 电脑 手机 头显 虚拟现实 桌面 窗口 键盘 鼠标 连接 网络 无线 有线 蓝牙 耳机 文件 文件管理器 开源 软件 软件商店 应用市场 应用宝 系统 设置 工具 计算器 游戏 音乐 视频 音频 播放 播放器 视频播放器 电影 动漫 小说 番茄 番茄小说 抖音 哔哩哔哩 腾讯 网易 通知 权限 密码 登录 注册 账号 确定 取消 返回 退出 关闭 打开 谢谢 谢谢你 对不起 没关系 不客气 再见 今天 明天 昨天 早上好 晚上好 早安 晚安 朋友 什么 怎么 为什么 我们 你们 他们 可以 没有 时间 现在 北京 上海 广州 深圳 天气 天气预报 中国人 人民 共和国 中华人民共和国 重庆 西安 银行 音量 翻译 输入 测试 输入文字 输入中文 中文输入法 切换 发送 复制 粘贴 你好啊 好的 没问题 我想 我想要 看看 地图 图片 照片 打字 屏幕 手柄 录屏 桌面应用 多屏 笔记 阅读 阅读器 电子书 邮箱 词典 聊天 相机 日历 闹钟 备忘录 文件管理 邮件 网址 网页 软件下载""".split()):
    add(pron(w),w,950000-i)
for group in """ni你呢尼泥拟逆 hao好号浩豪毫 wo我握窝哦卧 ta他她它塔 ma吗妈马嘛码 de的得地 di地第低弟底 shi是时事十使市式试世师识室实食石视 zhong中种重众钟终 guo国过果锅 ying应英影迎营赢硬 yong用永勇拥涌 shang上商伤尚赏 dian点电店典殿垫 ming名明命鸣铭 xian先现线显县限鲜闲仙 ai爱哎唉艾矮挨 li里李力理利离立礼丽安 an安按暗案岸俺 xi西系喜希习细息吸洗 jin今进金近仅尽紧斤禁 da大打达答搭带 xiao小笑消晓校效销消孝校 hao好号浩豪毫要 ya要呀亚压牙呀丫鸭 yao要药摇咬腰邀遥 yi一以已意义易亿医衣依移亦异宜 er二而儿耳尔 san三散伞 si四思死司似私丝寺斯 wu五无物务午武吴误屋舞雾 liu六流刘留柳路 qi七起其期气器企奇齐妻骑 ba八吧把爸巴拔霸 jiu九就久酒旧救究零 ling零领另令灵玲铃岭 bu不部步布补捕 ke可科课客克刻颗渴 you有又由友右游优油邮能 nen嫩恁 neng能 le了乐勒 la啦拉辣腊垃 a啊阿呵吖 o哦噢喔 en嗯恩摁 e额饿恶俄鹅得 ne呢哪那 me么麽 zai在再载灾仔 zhe这着者折者哲遮 na那哪拿纳娜呐 ge个各哥歌格隔阁 he和合何河喝核盒贺很 hen很恨狠痕 men们门闷焖 jia家加价假架佳甲驾 qu去取区曲趣驱趋渠 xia下夏厦虾侠霞吓 zhi之只知直值至指制志职纸治质置住 kan看砍刊堪稽 ren人任认忍仁仍刃委 dou都斗豆逗抖 hai还海害孩嗨 du读度都独毒路长 chang长常场厂唱尝昌肠 zhang张长章涨账掌障帐丈 chong重冲充虫宠崇 tu图土突兔途吐徒书 shu书数属输树术熟叔舒鼠述束暑瓜 lv绿率旅律吕虑滤驴履女 nv女钕""".split():
    k = simple(group)
    for i,c in enumerate(group[len(k):]):
        if k in chars.get(c,[]): add(k,c,1500000-i)
with open('pinyin.bin','wb') as out:
    out.write(struct.pack('<4sI',b'QP01',len(rows)))
    for (key,w),f in sorted(rows.items(),key=lambda row:(row[0][0],-row[1],row[0][1])):
        out.write(struct.pack('<BBI',len(key),len(w),f)+key.encode('ascii')+w.encode('utf-16le'))
print(len(rows),Path('pinyin.bin').stat().st_size)
with open('THIRD-PARTY-NOTICES.txt','w',encoding='utf-8') as out:
    print("Offline Pinyin dictionary. Derived from the following MIT-licensed data, normalized without tones, filtered and ranked for this VR keyboard.", file=out)
    for n,license in [
        ('pypinyin 0.56.0 — https://pypi.org/project/pypinyin/0.56.0/',get('LICENSE.txt')),
        ('pinyin-data — https://github.com/mozillazg/pinyin-data',Path('LICENSE-pinyin.txt').read_text(encoding='utf8')),
        ('phrase-pinyin-data — https://github.com/mozillazg/phrase-pinyin-data',Path('LICENSE-phrases.txt').read_text(encoding='utf8')),
        ('jieba 0.42.1 — https://pypi.org/project/jieba/0.42.1/ — https://github.com/fxsjy/jieba',Path('LICENSE-jieba.txt').read_text(encoding='utf8'))]:
        print('\n'+n+'\n'+license,file=out)
