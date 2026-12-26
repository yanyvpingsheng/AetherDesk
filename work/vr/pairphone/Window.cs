using System.Linq;
using System.Security.Cryptography;
using System.Collections.Generic;
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace QuestPhone {
static class Lang {
    static bool UseEnglish(){
        var setting=Environment.GetEnvironmentVariable("AETHERDESK_LANG");
        if(String.Equals(setting,"en",StringComparison.OrdinalIgnoreCase))return true;
        if(String.Equals(setting,"zh",StringComparison.OrdinalIgnoreCase))return false;
        return Thread.CurrentThread.CurrentUICulture.TwoLetterISOLanguageName!="zh";
    }
    public static volatile bool English=UseEnglish();
    public static string Pick(string zh,string en){return English?en:zh;}
}
static class Style {
    public static Color C(int rgb){return Color.FromArgb(255,Color.FromArgb(rgb));}
    public static readonly Color Ground=C(0xeff4f8), Ink=C(0x162f47), Muted=C(0x52697b), Active=C(0x086e68), Sea=C(0xddf5ef), Edge=C(0xd9e3eb);
    public static Font Font(float size,bool bold=false){return new Font(Lang.Pick("Microsoft YaHei UI","Segoe UI"),size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);}
    public static Font Font(Control owner,float size,bool bold=false){
        var font=Font(size,bold);
        owner.Disposed+=(s,e)=>font.Dispose();
        return font;
    }
    public static GraphicsPath Shape(float x,float y,float w,float h,float radius){
        var a=new GraphicsPath();float d=2*radius;
        a.AddArc(x,y,d,d,180,90);a.AddArc(x+w-d,y,d,d,270,90);
        a.AddArc(x+w-d,y+h-d,d,d,0,90);a.AddArc(x,y+h-d,d,d,90,90);
        a.CloseFigure();return a;
    }
    public static void Box(Graphics g,float x,float y,float w,float h,float r,Color fill,Color edge){
        using(var sh=Shape(x+.5f,y+.5f,w-1,h-1,r))
        using(var b=new SolidBrush(fill))
        using(var p=new Pen(edge)){g.FillPath(b,sh);g.DrawPath(p,sh);}
    }
    public static void Mark(Graphics g,int x,int y){
        var state=g.Save();g.TranslateTransform(x,y);
        Box(g,0,0,56,56,15,Active,Active);
        using(var outline=Shape(14,10,20,36,4))
        using(var p=new Pen(Color.White,2.6f))
        using(var a=new Pen(C(0x99f3d1),2.5f)){
            p.StartCap=p.EndCap=a.StartCap=a.EndCap=LineCap.Round;
            g.DrawPath(p,outline);g.DrawLine(p,22,40,26,40);
            g.DrawArc(a,29,20,15,15,-39,78);g.DrawArc(a,21,13,30,30,-39,78);
        }
        g.Restore(state);
    }
}
sealed class ActionButton : Button {
    public Color Fill,Ink;
    public bool Hot,Down;
    public ActionButton(string name,Color fill,Color ink){
        Text=name;Ink=ink;Fill=fill;FlatStyle=FlatStyle.Flat;Cursor=Cursors.Hand;
        Font=Style.Font(this,15,true);FlatAppearance.BorderSize=0;
        SetStyle(ControlStyles.AllPaintingInWmPaint|ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer,true);
    }
    protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);Hot=true;Invalidate();}
    protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);Hot=Down=false;Invalidate();}
    protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);Down=true;Invalidate();}
    protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);Down=false;Invalidate();}
    protected override void OnPaint(PaintEventArgs e){
        e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
        Color fill=!Enabled?Style.C(0xe5ecf0):Down?ControlPaint.Dark(Fill,.2f):Hot?ControlPaint.Light(Fill,.17f):Fill;
        Style.Box(e.Graphics,0,0,Width-1,Height-1,9,fill,Focused?Style.Ink:fill);
        TextRenderer.DrawText(e.Graphics,Text,Font,ClientRectangle,Enabled?Ink:Style.C(0x758899),
            TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.NoPrefix);
    }
}

sealed class Page : Panel {
    public Page(){DoubleBuffered=true;Size=new Size(844,686);BackColor=Style.Ground;}
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        Style.Mark(g,24,20);
        foreach(var box in new[]{new[]{22,94,326,315},new[]{361,94,461,315},new[]{22,422,800,155},new[]{22,590,800,78}})
            Style.Box(g,box[0],box[1],box[2],box[3],16,Color.White,Style.Edge);
    }
}
sealed class Window : Form {
    readonly Page page=new Page();
    readonly ComboBox pairAddress=new ComboBox(),connectAddress=new ComboBox(),devices=new ComboBox();
    readonly TextBox pass=new TextBox();
    readonly PictureBox codeImage=new PictureBox();
    readonly System.Windows.Forms.Timer watch=new System.Windows.Forms.Timer{Interval=1800};
    readonly ToolTip hint=new ToolTip();
    Label status,current,counter,found;
    ActionButton stop;
    bool busy=false,checking=false,closing=false,updating=false,awaitingDevice=false,renewQr=false;
    // The hub may navigate away during a passive scan. Pairing, connecting
    // and confirming an identity must complete before the page is replaced.
    internal bool IsBusy{get{return busy;}}
    bool ActivePage{get{return !closing&&!Disposing&&!IsDisposed&&Visible&&(TopLevel||Parent!=null&&Parent.Visible);}}
    string paired="",qrId="",qrPass="",pairId="",selectedIp="";
    DateTime expires;
    int revision;
    public Window(){
        Text=Lang.Pick("以太桌面 · 连接安卓手机","AetherDesk  ·  Phone discovery");StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;AutoScaleMode=AutoScaleMode.None;
        BackColor=Style.Ground;AutoScroll=true;ClientSize=new Size(844,686);
        if(Screen.PrimaryScreen.WorkingArea.Height<736)ClientSize=new Size(865,Math.Max(380,Screen.PrimaryScreen.WorkingArea.Height-64));
        Font=Style.Font(this,15);ShowIcon=false;Controls.Add(page);
        LabelAt(Lang.Pick("连接安卓手机","Connect Android phone"),96,17,424,34,25,Style.Ink,true);
        LabelAt(Lang.Pick("Android 11 及以上   ·   同一局域网   ·   电脑可使用网线","Android 11+   ·   Same network   ·   Ethernet OK"),96,53,486,24,15,Style.Muted);
        found=LabelAt(Lang.Pick("正在自动发现…","Discovering phones…"),534,23,258,46,15,Style.Active,true);
        found.TextAlign=ContentAlignment.MiddleRight;
        LabelAt(Lang.Pick("扫码配对","Scan to pair"),41,103,151,34,20,Style.Ink,true);
        ButtonAt(Lang.Pick("换二维码","New QR code"),207,103,124,34,Style.Sea,Style.Active,(s,e)=>NewQr());
        codeImage.Bounds=new Rectangle(73,136,225,225);codeImage.BackColor=Color.White;
        codeImage.SizeMode=PictureBoxSizeMode.CenterImage;page.Controls.Add(codeImage);
        counter=LabelAt("",36,362,298,35,14,Style.Active,true);counter.TextAlign=ContentAlignment.MiddleCenter;
        LabelAt(Lang.Pick("手机打开「无线调试」","Open Wireless debugging on your phone"),382,107,403,33,Lang.English?18:20,Style.Ink,true);
        LabelAt(Lang.Pick("选择「使用二维码配对设备」，扫描左侧二维码。","Tap ‘Pair device with QR code’ and scan the code.")+Environment.NewLine+Lang.Pick("电脑自动匹配手机，无需输入地址。","The PC will find the address automatically."),382,146,417,55,15,Style.Muted);
        LabelAt(Lang.Pick("也可以用六位配对码","Or use a six-digit pairing code"),382,217,409,28,17,Style.Ink,true);
        LabelAt(Lang.Pick("配对服务  ·  自动发现","Pairing service   ·   Auto-detected"),382,253,247,25,14,Style.Muted);
        LabelAt(Lang.Pick("临时配对码","Pairing code"),648,253,148,25,14,Style.Muted);
        Combo(pairAddress,382,282,250,false,Lang.Pick("选择手机的配对服务，只有一个时自动填写","Choose a pairing service. A single match is selected automatically."));
        pass.Font=Style.Font(pass,19);pass.UseSystemPasswordChar=true;pass.MaxLength=6;
        pass.Bounds=new Rectangle(648,281,151,34);pass.TextAlign=HorizontalAlignment.Center;
        pass.AccessibleName=Lang.Pick("六位临时配对码","Six-digit pairing code");pass.ShortcutsEnabled=false;page.Controls.Add(pass);
        pass.KeyDown+=async (s,e)=>{if(e.KeyCode==Keys.Enter){e.SuppressKeyPress=true;await PairNow();}};
        pairAddress.SelectedIndexChanged+=(s,e)=>{if(!updating){ClearPin();selectedIp=pairAddress.Text;}};
        ButtonAt(Lang.Pick("用配对码配对","Pair with code"),382,342,418,46,Style.Active,Color.White,async(s,e)=>await PairNow());
        LabelAt(Lang.Pick("已配对的手机","Paired phones"),43,433,230,33,18,Style.Ink,true);
        LabelAt(Lang.Pick("连接端口与配对端口不同，配对成功后自动查找。","The connection port is detected separately after pairing."),338,434,454,32,14,Style.Muted);
        Combo(connectAddress,43,476,320,false,Lang.Pick("无线调试主页上的连接地址","Connection address on the Wireless debugging screen"));
        ButtonAt(Lang.Pick("连接","Connect"),377,470,122,42,Style.Sea,Style.Active,async(s,e)=>await SelectPhone(false));
        Combo(devices,43,525,457,true,Lang.Pick("选择在线手机","Choose a connected phone"));
        ButtonAt(Lang.Pick("确认投屏","Start casting"),515,519,132,42,Style.Active,Color.White,async(s,e)=>await SelectPhone(true));
        stop=ButtonAt(Lang.Pick("停止投屏","Stop casting"),660,519,138,42,Style.C(0xfcece9),Style.C(0x9c4136),(s,e)=>Stop());
        current=LabelAt("",514,472,286,37,14,Style.Active,true);
        status=LabelAt(Lang.Pick("正在自动发现局域网配对服务。请核对设备后再确认投屏。","Discovering pairing services on your network. Check the device before you confirm casting."),43,597,755,63,15,Style.Muted);
        UpdateCurrent();NewQr();
        if(stop.Enabled)ShowMessage(Lang.Pick("已保存投屏手机。打开 VR 桌面后会自动连接，向右看可找到手机屏。关闭本窗口不影响投屏，无需重新扫码。","Phone saved. Open AetherDesk in VR and look to your right. You can close this window. No need to scan again."));
        watch.Tick+=async(s,e)=>await Scan();
        FormClosing+=(s,e)=>{if(busy){e.Cancel=true;ShowMessage(Lang.Pick("正在处理，请稍候再关闭。","Please wait for this operation to finish before closing."));}};
        ClientSizeChanged+=(s,e)=>CenterPage();
        VisibleChanged+=(s,e)=>{
            if(closing)return;
            if(!ActivePage){PauseDiscovery();return;}
            CenterPage();
            if(renewQr){renewQr=false;NewQr();}
        };
#if !PREVIEW
        VisibleChanged+=async(s,e)=>{if(ActivePage){watch.Start();await Scan();}};
#endif
    }
    void CenterPage(){
        if(TopLevel||closing)return;
        // The previous centred offset can make AutoScroll keep both bars
        // when the borderless host shrinks back to an exact fit.
        bool scroll=Width<page.Width||Height<page.Height;
        if(AutoScroll!=scroll)AutoScroll=scroll;
        var point=new Point(ClientSize.Width>=page.Width?(ClientSize.Width-page.Width)/2:AutoScrollPosition.X,
                            ClientSize.Height>=page.Height?(ClientSize.Height-page.Height)/2:AutoScrollPosition.Y);
        if(page.Location!=point)page.Location=point;
    }
    void ClearPin(){
        pass.Clear();
        if(pass.IsHandleCreated)pass.ClearUndo();
    }
    void PauseDiscovery(){
        // Adb.Scan can still be in flight. Invalidate that result even if
        // this same child is shown again before the scan finishes.
        ++revision;watch.Stop();
        renewQr=renewQr||qrId.Length!=0;
        ClearPin();ClearQr();
    }
    protected override void Dispose(bool disposing){
        if(disposing&&!closing){
            closing=true;
            PauseDiscovery();
            watch.Dispose();hint.Dispose();
            paired=pairId=selectedIp="";
            awaitingDevice=renewQr=false;
            updating=true;
            pairAddress.Items.Clear();pairAddress.Text="";
            connectAddress.Items.Clear();connectAddress.Text="";
            devices.Items.Clear();
        }
        base.Dispose(disposing);
    }
    static string RandomHex(int bytes){
        byte[] b=new byte[bytes];using(var rng=RandomNumberGenerator.Create()){rng.GetBytes(b);}
        return BitConverter.ToString(b).Replace("-","").ToLowerInvariant();
    }
    void ClearQr(){
        qrId=qrPass="";var image=codeImage.Image;codeImage.Image=null;if(image!=null)image.Dispose();
    }
    void NewQr(){
        awaitingDevice=false;
        ClearQr();
#if PREVIEW
        qrId="studio-0123456789abcdef";qrPass="abcdef0123456789abcdef01";
#else
        qrId="studio-"+RandomHex(8);qrPass=RandomHex(12);
#endif
        codeImage.Image=Qr.Render("WIFI:T:ADB;S:"+qrId+";P:"+qrPass+";;",225);
        expires=DateTime.UtcNow.AddMinutes(3);counter.Text=Lang.Pick("仅供本次配对   ·   3 分钟内有效","Single use   ·   Expires in 3 minutes");
    }
    Label LabelAt(string text,int x,int y,int w,int h,float size,Color color,bool bold=false){
        var l=new Label{Bounds=new Rectangle(x,y,w,h),Text=text,ForeColor=color,
            BackColor=y<88?page.BackColor:Color.White,TextAlign=ContentAlignment.MiddleLeft,UseMnemonic=false,AutoEllipsis=true};
        l.Font=Style.Font(l,size,bold);
        page.Controls.Add(l);return l;
    }
    ActionButton ButtonAt(string text,int x,int y,int w,int h,Color fill,Color ink,EventHandler callback){
        var b=new ActionButton(text,fill,ink){Bounds=new Rectangle(x,y,w,h),BackColor=y<88?page.BackColor:Color.White};
        b.Click+=callback;page.Controls.Add(b);return b;
    }
    void Combo(ComboBox c,int x,int y,int w,bool select,string tip){
        c.DropDownStyle=select?ComboBoxStyle.DropDownList:ComboBoxStyle.DropDown;
        c.Bounds=new Rectangle(x,y,w,34);c.Font=Style.Font(c,17);
        c.AccessibleName=tip;c.MaxLength=96;c.MaxDropDownItems=7;c.ForeColor=Style.Ink;
        c.DropDownWidth=Math.Max(310,w);hint.SetToolTip(c,tip);page.Controls.Add(c);
    }

    static void Populate(ComboBox control,List<string> found,string preferred){
        if(control.DroppedDown||control.Focused&&control.SelectedIndex<0&&control.Text.Length>0)return;
        var old=control.Text;
        string target=found.Contains(preferred)?preferred:found.Contains(old)?old:found.Count==1?found[0]:"";
        if(control.Items.Cast<string>().SequenceEqual(found)&&old==target)return;
        control.BeginUpdate();control.Items.Clear();foreach(var line in found)control.Items.Add(line);
        control.SelectedIndex=found.IndexOf(target);if(control.SelectedIndex<0)control.Text="";
        control.EndUpdate();
    }
    public void Fill(Discovery list){
        updating=true;
        try{
            var prior=pairAddress.Text;
            Populate(pairAddress,list.Pair,selectedIp);
            if(prior!=pairAddress.Text&&pass.Text.Length>0){ClearPin();ShowMessage(Lang.Pick("配对服务已变化，已清空旧配对码。请核对后重新填写。","The service changed. The old code was cleared. Check and enter the new code."));}
            string preferred=list.Matched(paired,pairId);
            Populate(connectAddress,list.Connect,preferred);
            if(!devices.DroppedDown){
                var was=devices.SelectedItem as Device;
                var keep=list.Devices.FindIndex(x=>was!=null&&x.Serial==was.Serial);
                int match=list.Devices.FindIndex(x=>x.Address==preferred);
                if(!devices.Items.Cast<Device>().Select(x=>x.Serial+x.Name+x.Address).SequenceEqual(list.Devices.Select(x=>x.Serial+x.Name+x.Address))){
                    devices.BeginUpdate();devices.Items.Clear();foreach(var x in list.Devices)devices.Items.Add(x);
                    devices.SelectedIndex=match>=0?match:keep>=0?keep:list.Devices.Count==1?0:-1;devices.EndUpdate();
                }
            }
            found.Text=Lang.Pick("自动发现    ","Found   ")+list.Pair.Count+Lang.Pick(" 个配对服务  ·  "," pairing   ·   ")+list.Devices.Count+Lang.Pick(" 台在线"," online");
        }finally{updating=false;}
    }
    async Task Scan(){
        if(busy||checking||!ActivePage)return;
        checking=true;int rev=revision;
        try{
            if(qrId!=""&&DateTime.UtcNow>expires)NewQr();
            var snap=await Task.Run(()=>Adb.Scan());
            if(busy||!ActivePage||rev!=revision)return;
            Fill(snap);
            if(busy||!ActivePage||rev!=revision)return;
            string addr;
            if(qrId!=""&&DateTime.UtcNow<expires&&snap.QR.TryGetValue(qrId,out addr)&&Discovery.Private(addr)){
                string key=qrPass;ClearQr();counter.Text=Lang.Pick("已识别扫码设备，正在配对…","Scanned. Pairing…");
                await Run(Lang.Pick("识别到本次扫码的手机，正在进行无线配对…","QR code recognized. Pairing wirelessly…"),async()=>{
                    try{await FinishPair(addr,key,true);}finally{key=null;}
                });
                if(ActivePage&&qrId=="")counter.Text=paired==addr?Lang.Pick("已完成配对","Paired"):Lang.Pick("点击「换二维码」重新扫描","Select New QR code to scan again");
            }else if(awaitingDevice){
                string dest;
                if(pairId!=""&&snap.Services.TryGetValue(pairId,out dest)){
                    var device=snap.Devices.FirstOrDefault(x=>x.Address==dest);
                    if(device!=null){
                        awaitingDevice=false;
                        await Run(Lang.Pick("已发现刚才配对的手机，正在核对身份…","Paired phone found. Verifying identity…"),()=>Confirm(device));
                    }
                }
            }
        }catch{if(ActivePage&&rev==revision)found.Text=Lang.Pick("正在重试自动发现…","Retrying discovery…");}
        finally{checking=false;}
    }
    void ShowMessage(string text,bool error=false){
        if(closing)return;
        status.ForeColor=error?Style.C(0x9c4136):Style.Active;status.Text=text;status.Refresh();
    }
    void UpdateCurrent(){
        var saved=Store.Current();stop.Enabled=saved!="";
        current.Text=saved!=""?Lang.Pick("投屏目标    ","Cast to    ")+saved:Lang.Pick("尚未选择投屏手机","No phone selected");
        hint.SetToolTip(current,current.Text);
    }
    async Task Run(string msg,Func<Task> operation){
        if(busy||!ActivePage)return;
        try{
            revision++;busy=true;page.Enabled=false;ShowMessage(msg);
            await operation();
        }catch(Friendly err){ShowMessage(err.Message,true);}
         catch(IOException){ShowMessage(Lang.Pick("配置文件正在使用中，请稍后重试。","Settings in use. Try again shortly."),true);}
         catch(UnauthorizedAccessException){ShowMessage(Lang.Pick("无法写入投屏配置，请检查程序目录的写入权限。","Cannot save your selection. Check write access to the app folder."),true);}
         catch(Exception){ShowMessage(Lang.Pick("本次操作未完成，请检查 ADB、网络或文件夹权限后重试。","Check ADB, the network and folder permissions, then try again."),true);}
        finally{busy=false;if(!closing){page.Enabled=true;UpdateCurrent();}}
    }
    string Address(ComboBox c){
        string s=c.Text.Trim().Replace('：',':');
        if(!Discovery.Private(s))throw new Friendly(Lang.Pick("请按 192.168.1.20:41521 的格式输入手机显示的局域网 IPv4 地址和端口。","Enter the local IPv4 address and port shown on the phone, for example 192.168.1.20:41521."));
        return s;
    }

    async Task PairNow(){
        await Run(Lang.Pick("正在配对，请保持手机配对码弹窗打开…","Pairing. Keep the pairing code dialog open on your phone…"),async()=>{
            string addr=Address(pairAddress);
            string key=pass.Text;ClearPin();
            if(!Adb.IsCode(key))throw new Friendly(Lang.Pick("请填写手机配对弹窗里的六位数字，或直接扫码。","Enter the six digits from the pairing dialog, or scan the QR code."));
            try{await FinishPair(addr,key,false);}finally{key=null;}
        });
    }
    async Task FinishPair(string addr,string code,bool qr){
        awaitingDevice=false;paired=pairId="";
        try{
            string id=await Task.Run(()=>Adb.Pair(addr,code,qr));
            if(!ActivePage)return;
            pairId=id;
        }
        finally{code=null;}
        paired=addr;ClearQr();counter.Text=Lang.Pick("配对完成","Paired");
        ShowMessage(Lang.Pick("配对成功，正在按手机身份自动匹配连接端口…","Paired. Finding the connection port for your phone…"));
        bool requested=false;
        for(int i=0;i<10;i++){
            if(i>0)await Task.Delay(820);
            if(!ActivePage)return;
            var list=await Task.Run(()=>Adb.Scan());
            if(!ActivePage)return;
            Fill(list);
            var endpoint=list.Matched(paired,pairId);
            if(endpoint==null)continue;
            var d=list.Devices.FirstOrDefault(x=>x.Address==endpoint);
            if(d!=null){await Confirm(d);return;}
            if(!requested&&i>=1&&pairId!=""&&list.Services.ContainsKey(pairId)&&list.Services[pairId]==endpoint){
                requested=true;await Task.Run(()=>Adb.Connect(endpoint));
            }
        }
        awaitingDevice=true;
        ShowMessage(Lang.Pick("配对已保存，仍在查找连接端口。若列表为空，请在手机上关掉再打开「无线调试」，无需重扫。出现手机后点「确认投屏」。","Paired. Still looking for a port. If the list stays empty, turn Wireless debugging off and on. Choose your phone, then select Start casting."));
    }
    async Task SelectPhone(bool existing){
        await Run(Lang.Pick("正在核对手机身份，请解锁手机并确认无线调试。","Verifying phone. Unlock it and allow wireless debugging."),async()=>{
            Device chosen=existing?devices.SelectedItem as Device:null;
            if(existing&&chosen==null)throw new Friendly(Lang.Pick("请先在下拉列表选择在线手机，或点击上面的连接按钮。","Select an online phone or use the Connect button above."));
            string address=existing?chosen.Address:Address(connectAddress);
            if(!existing){
                if(address==paired||address==pairAddress.Text.Trim().Replace('：',':'))
                    throw new Friendly(Lang.Pick("请选择无线调试主页上的连接服务，不能使用配对端口。","Choose the connection port shown on the main Wireless debugging screen. The pairing port is temporary."));
                if(!devices.Items.Cast<Device>().Any(x=>x.Address==address))
                    await Task.Run(()=>Adb.Connect(address));
            }
            if(!ActivePage)return;
            var list=await Task.Run(()=>Adb.Scan());
            if(!ActivePage)return;
            Fill(list);
            await Confirm(list.Find(address,existing?chosen.Serial:null));
        });
    }
    async Task Confirm(Device d){
            awaitingDevice=false;
            Identity phone=await Task.Run(()=>Adb.Read(d));
            if(!ActivePage)return;
            var message=Lang.Pick("型号    ","Model    ")+phone.Model+Lang.Pick("\n连接    ","\nConnection    ")+d.Label+Lang.Pick("\n序列号    ","\nSerial number    ")+phone.Number+
                Lang.Pick("\n\n确认将这部手机的屏幕显示在 VR 桌面上，并允许用手柄操作它吗？\n\n手机可能会要求确认录制或投屏，请在手机上允许。","\n\nShow this phone in AetherDesk and allow your VR controllers to operate it?\n\nYou may also need to allow screen recording or casting on your phone.");
            if(MessageBox.Show(TopLevelControl??this,message,Lang.Pick("核对手机并确认投屏","Confirm phone and casting"),MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes){
                ShowMessage(Lang.Pick("已取消选择，原投屏设置保持不变。","Cancelled. Previous selection kept."));return;
            }
            if(!ActivePage)return;
            ShowMessage(Lang.Pick("正在复核目标并保存选择…","Verifying and saving your selection…"));
            var checkedPhone=await Task.Run(()=>Adb.Read(Adb.Scan().Find(d.Address,d.Serial)));
            if(!ActivePage)return;
            if(checkedPhone.Number!=phone.Number||checkedPhone.Model!=phone.Model)throw new Friendly(Lang.Pick("手机身份有变化，请刷新并重新选择。","Device identity changed. Refresh and select your phone again."));
            Store.Save(checkedPhone);
            ShowMessage(Lang.Pick("已选择 ","Selected ")+phone.Model+Lang.Pick("。打开 VR 桌面后向右看，手机屏会自动出现。关闭本窗口不影响投屏，若手机提示授权请确认。",". Open AetherDesk in VR and look to your right. Approve any prompts on your phone. You can close this window."));
    }
    void Stop(){
        if(busy||!ActivePage)return;
        try{awaitingDevice=false;Store.Stop();UpdateCurrent();ShowMessage(Lang.Pick("已清除手机投屏目标。电脑与手机的配对关系保留，其他 ADB 设备不受影响。","Casting stopped. This phone stays paired. Other ADB devices are unaffected."));}
        catch{ShowMessage(Lang.Pick("未能清除手机投屏配置，请检查文件权限后重试。","Could not clear casting settings. Check folder permissions and try again."),true);}
    }
}
}
