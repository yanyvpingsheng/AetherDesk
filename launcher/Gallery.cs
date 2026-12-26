using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;

// Screenshots are published by Snap via an atomic rename into 截图.
// The gallery only reads PNGs. Its display copies never retain a file handle.
public sealed class Gallery : UserControl {
    static Color C(int rgb){return Color.FromArgb(255,Color.FromArgb(rgb));}
    static readonly Color Ground=C(0xeff4f8),Ink=C(0x162f47),Muted=C(0x52697b),
        Accent=C(0x086e68),Sea=C(0xddf5ef),Edge=C(0xd9e3eb),Matte=C(0x172c3e);
    static GraphicsPath Shape(Rectangle r,int radius){
        var path=new GraphicsPath();
        int d=Math.Max(1,Math.Min(2*radius,Math.Min(r.Width-1,r.Height-1)));
        path.AddArc(r.X+.5f,r.Y+.5f,d,d,180,90);
        path.AddArc(r.Right-d-.5f,r.Y+.5f,d,d,270,90);
        path.AddArc(r.Right-d-.5f,r.Bottom-d-.5f,d,d,0,90);
        path.AddArc(r.Left+.5f,r.Bottom-d-.5f,d,d,90,90);
        path.CloseFigure();return path;
    }
    static void Box(Graphics g,Rectangle r,int radius,Color color,Color edge){
        if(r.Width<3||r.Height<3)return;
        using(var path=Shape(r,radius))
        using(var b=new SolidBrush(color))
        using(var pen=new Pen(edge)){g.FillPath(b,path);g.DrawPath(pen,path);}
    }
    static void Type(Graphics g,Rectangle r,string value,Font font,Color color,bool center){
        TextRenderer.DrawText(g,value,font,r,color,TextFormatFlags.NoPrefix|TextFormatFlags.SingleLine|
            TextFormatFlags.EndEllipsis|TextFormatFlags.VerticalCenter|TextFormatFlags.NoPadding|
            (center?TextFormatFlags.HorizontalCenter:TextFormatFlags.Left));
    }
    sealed class Command : Button {
        readonly int arrow;
        readonly bool primary;
        bool hover,down;
        public Command(bool dark,int direction){
            primary=dark;arrow=direction;FlatStyle=FlatStyle.Flat;FlatAppearance.BorderSize=0;
            Cursor=Cursors.Hand;UseMnemonic=false;
            SetStyle(ControlStyles.AllPaintingInWmPaint|ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer,true);
        }
        protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);hover=true;Invalidate();}
        protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);hover=down=false;Invalidate();}
        protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);down=true;Invalidate();}
        protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);down=false;Invalidate();}
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
            Color text=!Enabled?C(0x8193a1):primary?Color.White:Accent;
            Color fill=!Enabled?C(0xeaf0f4):primary?(down?C(0x04534f):hover?C(0x0c8078):Accent):
                down?C(0xb2e0d7):hover?C(0xcbede5):Sea;
            Box(g,ClientRectangle,10,fill,Focused&&ShowFocusCues?Ink:fill);
            if(arrow==0)Type(g,ClientRectangle,Text,Font,text,true);
            else using(var pen=new Pen(text,2.4f)){
                pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
                int x=Width/2,y=Height/2;
                g.DrawLines(pen,new[]{new Point(x-3*arrow,y-6),new Point(x+3*arrow,y),new Point(x-3*arrow,y+6)});
            }
        }
    }
    sealed class Shot {
        public string File,Label;
        public DateTime Taken,Modified;
        public long Bytes;
        public Size Pixels;
        public Bitmap Thumb;
        public bool Failed;
        public void Clear(){if(Thumb!=null)Thumb.Dispose();Thumb=null;}
    }
    sealed class Decoded : IDisposable {
        public Bitmap Large,Small;
        public Size Pixels;
        public void Dispose(){if(Large!=null)Large.Dispose();if(Small!=null)Small.Dispose();}
    }
    readonly string folder;
    readonly Command refresh=new Command(false,0),browse=new Command(false,0),open=new Command(true,0),
        prev=new Command(false,-1),next=new Command(false,1);
    readonly Timer timer=new Timer{Interval=2400};
    readonly ToolTip tips=new ToolTip();
    List<Shot> shots=new List<Shot>();
    readonly List<Shot> loaded=new List<Shot>();
    Bitmap preview;
    Font title,heading,body,button;
    int index,first,slots=5,over=-1;
    bool chinese,closed,scanning,decoding,initialized,scanError,scanned;
    Rectangle image,strip,card;
    Shot Current{get{return shots.Count==0?null:shots[index];}}
    bool Active{get{return !closed&&initialized&&Visible&&IsHandleCreated;}}
    string T(string zh,string en){return chinese?zh:en;}
    public Gallery(string root,bool zh){
        folder=Path.Combine(Path.GetFullPath(root),"截图");
        DoubleBuffered=true;BackColor=Ground;AutoScaleMode=AutoScaleMode.None;
        SetStyle(ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);
        Size=new Size(844,686);
        Controls.AddRange(new Control[]{refresh,browse,open,prev,next});
        refresh.BackColor=browse.BackColor=Ground;
        open.BackColor=prev.BackColor=next.BackColor=Color.White;
        refresh.Click+=delegate{Scan(true);};
        browse.Click+=delegate{OpenFile(true);};
        open.Click+=delegate{OpenFile(false);};
        prev.Click+=delegate{Choose(index-1);};
        next.Click+=delegate{Choose(index+1);};
        timer.Tick+=delegate{Scan(false);};
        SetLanguage(zh);
        initialized=true;
        Arrange();
    }
    void ClearFonts(){
        if(title!=null){title.Dispose();heading.Dispose();body.Dispose();button.Dispose();}
    }
    public void SetLanguage(bool zh){
        if(closed)return;
        chinese=zh;
        string face=T("Microsoft YaHei UI","Segoe UI");
        var oldButton=button;
        if(title!=null){title.Dispose();heading.Dispose();body.Dispose();}
        title=new Font(face,25,FontStyle.Bold,GraphicsUnit.Pixel);
        heading=new Font(face,19,FontStyle.Bold,GraphicsUnit.Pixel);
        body=new Font(face,15,FontStyle.Regular,GraphicsUnit.Pixel);
        button=new Font(face,15,FontStyle.Bold,GraphicsUnit.Pixel);
        refresh.Font=browse.Font=open.Font=prev.Font=next.Font=button;
        if(oldButton!=null)oldButton.Dispose();
        AccessibleName=T("截图相册","Screenshots");
        refresh.Text=T("刷新","Refresh");open.Text=T("打开原图","Open original");
        browse.Text=Current==null?T("打开文件夹","Open folder"):T("打开所在位置","Show in folder");
        prev.AccessibleName=T("上一张","Previous screenshot");
        next.AccessibleName=T("下一张","Next screenshot");
        tips.SetToolTip(prev,prev.AccessibleName+"  (←)");
        tips.SetToolTip(next,next.AccessibleName+"  (→)");
        tips.SetToolTip(refresh,refresh.Text+"  (F5)");
        tips.SetToolTip(browse,T("在资源管理器中定位截图","Show in File Explorer"));
        tips.SetToolTip(open,T("使用默认图片查看器打开","Open with the default image viewer"));
        Invalidate();
    }
    protected override void OnHandleCreated(EventArgs e){base.OnHandleCreated(e);Watch();}
    protected override void OnHandleDestroyed(EventArgs e){timer.Stop();base.OnHandleDestroyed(e);}
    protected override void OnVisibleChanged(EventArgs e){base.OnVisibleChanged(e);Watch();}
    void Watch(){
        if(!initialized||closed)return;
        if(Active){timer.Start();Scan(false);Pump();}
        else{timer.Stop();ClearImages();}
    }
    void ClearPreview(){if(preview!=null)preview.Dispose();preview=null;}
    void ClearImages(){
        ClearPreview();
        foreach(var shot in loaded)shot.Clear();
        loaded.Clear();
    }
    protected override void Dispose(bool disposing){
        if(disposing&&!closed){
            closed=true;timer.Dispose();tips.Dispose();ClearImages();ClearFonts();
        }
        base.Dispose(disposing);
    }
    static bool Linked(string path){return (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0;}
    static List<Shot> ReadFolder(string path){
        var list=new List<Shot>();
        var dir=new DirectoryInfo(path);
        if(!dir.Exists)return list;
        if(Linked(path))throw new IOException();
        foreach(var file in dir.EnumerateFiles("*.png",SearchOption.TopDirectoryOnly)){
            if(!file.Extension.Equals(".png",StringComparison.OrdinalIgnoreCase)||
                (file.Attributes&FileAttributes.ReparsePoint)!=0)continue;
            string name=Path.GetFileNameWithoutExtension(file.Name);
            DateTime when=file.LastWriteTime;
            DateTime capture;
            if(name.Length>24&&name[23]=='_'&&DateTime.TryParseExact(name.Substring(0,23),
                "yyyy-MM-dd_HH-mm-ss-fff",CultureInfo.InvariantCulture,DateTimeStyles.None,out capture)){
                name=name.Substring(24);when=capture;
            }
            list.Add(new Shot{File=file.FullName,Label=name,Bytes=file.Length,Taken=when,Modified=file.LastWriteTimeUtc});
        }
        list.Sort(delegate(Shot a,Shot b){
            int order=b.Taken.CompareTo(a.Taken);
            return order!=0?order:StringComparer.OrdinalIgnoreCase.Compare(b.File,a.File);
        });
        return list;
    }
    async void Scan(bool force){
        if(!Active||scanning)return;
        scanning=true;
        try{
            var list=await Task.Run(()=>ReadFolder(folder));
            if(!Active)return;
            bool changed=!scanned||force||scanError||list.Count!=shots.Count;
            var old=new Dictionary<string,Shot>(StringComparer.Ordinal);
            foreach(var shot in shots)old[shot.File]=shot;
            for(int i=0;i<list.Count;i++){
                Shot prior;
                if(old.TryGetValue(list[i].File,out prior)&&prior.Modified==list[i].Modified&&prior.Bytes==list[i].Bytes){
                    list[i]=prior;
                    if(force)prior.Failed=false;
                }
                if(!changed&&shots[i]!=list[i])changed=true;
            }
            scanError=false;scanned=true;
            if(changed){
                var previous=Current;
                // Follow fresh captures at the head of the list, but never
                // displace someone browsing an older image.
                int keep=index==0||previous==null?0:list.FindIndex(s=>s.File==previous.File);
                shots=list;
                index=keep<0?Math.Max(0,Math.Min(index,list.Count-1)):keep;
                if(previous!=Current)ClearPreview();
                UpdateSelection();
            }
        }catch(Exception){if(Active){scanned=true;scanError=true;Invalidate();}}
        finally{scanning=false;}
    }
    static int Big(byte[] bytes,int i){
        return bytes[i]<<24|bytes[i+1]<<16|bytes[i+2]<<8|bytes[i+3];
    }
    static Bitmap ResizeCopy(Image src,int maxWidth,int maxHeight){
        double fit=Math.Min(1.0,Math.Min(maxWidth/(double)src.Width,maxHeight/(double)src.Height));
        var bmp=new Bitmap(Math.Max(1,(int)Math.Round(src.Width*fit)),Math.Max(1,(int)Math.Round(src.Height*fit)),PixelFormat.Format32bppPArgb);
        try{
            using(var g=Graphics.FromImage(bmp)){
                g.InterpolationMode=InterpolationMode.HighQualityBilinear;
                g.PixelOffsetMode=PixelOffsetMode.Half;
                g.DrawImage(src,new Rectangle(0,0,bmp.Width,bmp.Height),0,0,src.Width,src.Height,GraphicsUnit.Pixel);
            }
            return bmp;
        }catch{bmp.Dispose();throw;}
    }
    static Decoded Decode(string directory,string path,bool large){
        var decoded=new Decoded();
        try{
            if(Linked(directory)||Linked(path))throw new IOException();
            using(var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)){
                // Check PNG signature and IHDR before GDI+ allocates any pixels.
                if(f.Length<33||f.Length>96L*1024*1024)throw new InvalidDataException();
                var header=new byte[24];
                if(f.Read(header,0,24)!=24||Big(header,0)!=unchecked((int)0x89504e47)||
                   Big(header,4)!=0x0d0a1a0a||Big(header,8)!=13||Big(header,12)!=0x49484452)
                    throw new InvalidDataException();
                int w=Big(header,16),h=Big(header,20);
                if(w<1||h<1||w>16384||h>16384||(long)w*h>36000000)throw new InvalidDataException();
                f.Position=0;
                using(var src=Image.FromStream(f,false,false)){
                    if(src.Width!=w||src.Height!=h)throw new InvalidDataException();
                    decoded.Pixels=new Size(w,h);
                    if(large)decoded.Large=ResizeCopy(src,2400,1600);
                    decoded.Small=ResizeCopy(decoded.Large??src,300,180);
                }
            }
            return decoded;
        }catch(Exception){decoded.Dispose();return null;}
    }
    bool InStrip(Shot shot){
        for(int i=first;i<Math.Min(first+slots,shots.Count);i++)if(shots[i]==shot)return true;
        return false;
    }
    async void Pump(){
        // One decoder, only the selected preview and visible thumbnails.
        // Re-evaluate priorities when a key is held or the window resizes.
        if(decoding||!Active)return;
        decoding=true;
        try{
            while(Active&&Current!=null){
                Shot shot=Current;
                bool large=preview==null&&!shot.Failed;
                if(!large){
                    shot=null;
                    for(int i=first;i<Math.Min(first+slots,shots.Count);i++){
                        if(shots[i].Thumb==null&&!shots[i].Failed){shot=shots[i];break;}
                    }
                    if(shot==null)break;
                }
                using(var d=await Task.Run(()=>Decode(folder,shot.File,large))){
                    if(!Active||!InStrip(shot))continue;
                    if(d==null)shot.Failed=true;
                    else{
                        shot.Pixels=d.Pixels;
                        if(shot.Thumb==null){shot.Thumb=d.Small;d.Small=null;loaded.Add(shot);}
                        if(large&&shot==Current){ClearPreview();preview=d.Large;d.Large=null;}
                    }
                    open.Enabled=preview!=null;
                    Invalidate();
                }
            }
        }finally{decoding=false;}
    }
    void OpenFile(bool directory){
        Shot item=Current;
        try{
            if(directory)Directory.CreateDirectory(folder);
            if(Linked(folder)||(item!=null&&Linked(item.File)))throw new IOException();
            if(directory&&item!=null){
                GalleryShell.SelectFile(item.File);
                return;
            }
            if(!directory&&(item==null||preview==null))return;
            var info=new ProcessStartInfo(directory?folder:item.File){UseShellExecute=true,Verb="open"};
            using(Process.Start(info)){}
        }catch(Exception){
            Scan(true);
            MessageBox.Show(this,T("无法打开，请检查截图文件和目录权限。","Could not open the screenshot or its folder."),
                AccessibleName,MessageBoxButtons.OK,MessageBoxIcon.Information);
        }
    }
    protected override void OnResize(EventArgs e){base.OnResize(e);if(initialized&&!closed)Arrange();}
    void Arrange(){
        int w=ClientSize.Width,h=ClientSize.Height;
        refresh.SetBounds(w-264,27,95,40);browse.SetBounds(w-159,27,137,40);
        strip=new Rectangle(22,h-130,Math.Max(1,w-44),111);
        card=new Rectangle(22,94,Math.Max(1,w-44),Math.Max(1,h-237));
        image=Rectangle.Inflate(card,-14,-14);image.Height=Math.Max(1,image.Height-60);
        open.SetBounds(w-188,card.Bottom-57,148,40);
        prev.SetBounds(strip.Left+15,strip.Top+32,39,47);
        next.SetBounds(strip.Right-54,strip.Top+32,39,47);
        slots=Math.Max(1,Math.Min(15,(strip.Width-116)/124));
        UpdateSelection();
    }
    void Choose(int to){
        if(shots.Count==0)return;
        to=Math.Max(0,Math.Min(shots.Count-1,to));
        if(to==index)return;
        index=to;ClearPreview();UpdateSelection();
    }
    void UpdateSelection(){
        first=Math.Max(0,Math.Min(shots.Count-slots,index-slots/2));
        for(int i=loaded.Count-1;i>=0;i--){
            if(InStrip(loaded[i]))continue;
            loaded[i].Clear();loaded.RemoveAt(i);
        }
        over=-1;
        bool any=Current!=null;
        browse.Text=any?T("打开所在位置","Show in folder"):T("打开文件夹","Open folder");
        open.Visible=prev.Visible=next.Visible=any;
        prev.Enabled=index>0;next.Enabled=index+1<shots.Count;
        open.Enabled=preview!=null;
        AccessibleDescription=any?Path.GetFileName(Current.File):"";
        Invalidate();Pump();
    }
    Rectangle Thumbnail(int item){
        int stride=Math.Max(1,Math.Min(164,(strip.Width-124)/slots));
        int left=strip.Left+(strip.Width-Math.Min(slots,shots.Count)*stride)/2;
        return new Rectangle(left+(item-first)*stride+4,strip.Top+13,Math.Max(1,stride-8),85);
    }
    int Hit(Point point){
        for(int i=first;i<Math.Min(shots.Count,first+slots);i++)if(Thumbnail(i).Contains(point))return i;
        return -1;
    }
    protected override void OnMouseMove(MouseEventArgs e){
        base.OnMouseMove(e);
        int hover=Hit(e.Location);
        if(over!=hover){over=hover;Invalidate(strip);}
        Cursor=hover>=0||preview!=null&&image.Contains(e.Location)?Cursors.Hand:Cursors.Default;
    }
    protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);over=-1;Cursor=Cursors.Default;Invalidate(strip);}
    protected override void OnMouseDown(MouseEventArgs e){
        base.OnMouseDown(e);
        if(e.Button!=MouseButtons.Left)return;
        Focus();
        int hit=Hit(e.Location);
        if(hit>=0)Choose(hit);
    }
    protected override void OnMouseDoubleClick(MouseEventArgs e){
        base.OnMouseDoubleClick(e);
        if(e.Button==MouseButtons.Left&&image.Contains(e.Location))OpenFile(false);
    }
    protected override void OnMouseWheel(MouseEventArgs e){
        if(e.Delta!=0&&shots.Count>0)Choose(index-Math.Sign(e.Delta));
        else base.OnMouseWheel(e);
    }
    protected override bool ProcessCmdKey(ref Message msg,Keys keyData){
        switch(keyData){
            case Keys.Left:Choose(index-1);return true;
            case Keys.Right:Choose(index+1);return true;
            case Keys.Home:Choose(0);return true;
            case Keys.End:Choose(shots.Count-1);return true;
            case Keys.PageUp:Choose(index-slots);return true;
            case Keys.PageDown:Choose(index+slots);return true;
            case Keys.F5:Scan(true);return true;
            case Keys.Enter:if(ActiveControl==null){OpenFile(false);return true;}break;
        }
        return base.ProcessCmdKey(ref msg,keyData);
    }
    string Source(string value){
        if(chinese)return value=="VR视野"?"VR 视野":value;
        switch(value){
            case "主屏":return "Main display";
            case "VR视野":return "VR view";
            case "应用商店":return "App store";
            case "安卓应用":return "Android app";
            case "手机":return "Phone";
            case "截图":return "Screenshot";
        }
        return value.StartsWith("副屏",StringComparison.Ordinal)?"Display "+value.Substring(2):value;
    }
    static void Picture(Graphics g,Image src,Rectangle target,bool fill){
        if(target.Width<2||target.Height<2)return;
        float x=target.Width/(float)src.Width,y=target.Height/(float)src.Height;
        float factor=fill?Math.Max(x,y):Math.Min(x,y);
        int w=Math.Max(1,(int)Math.Round(src.Width*factor)),h=Math.Max(1,(int)Math.Round(src.Height*factor));
        var state=g.Save();
        using(var path=Shape(target,fill?7:10))g.SetClip(path,CombineMode.Intersect);
        g.InterpolationMode=InterpolationMode.HighQualityBilinear;
        g.PixelOffsetMode=PixelOffsetMode.Half;
        g.DrawImage(src,new Rectangle(target.Left+(target.Width-w)/2,target.Top+(target.Height-h)/2,w,h),0,0,src.Width,src.Height,GraphicsUnit.Pixel);
        g.Restore(state);
    }
    static void Emblem(Graphics g,int x,int y,int size,bool pale){
        var state=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(size/56f,size/56f);
        Box(g,new Rectangle(0,0,56,56),15,pale?Sea:Accent,pale?Sea:Accent);
        using(var p=new Pen(pale?Accent:Color.White,2.4f))
        using(var dot=new SolidBrush(pale?C(0x30ac93):C(0xa8efd7)))
        using(var outline=Shape(new Rectangle(11,14,34,29),6)){
            p.LineJoin=LineJoin.Round;g.DrawPath(p,outline);g.FillEllipse(dot,17,19,6,6);
            g.DrawLines(p,new[]{new Point(12,36),new Point(21,29),new Point(27,34),new Point(36,24),new Point(44,32)});
        }
        g.Restore(state);
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        if(!initialized||closed||Width<330||Height<310)return;
        var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        Emblem(g,24,20,56,false);
        Type(g,new Rectangle(96,15,Width-370,36),AccessibleName,title,Ink,false);
        string subtitle=!scanned?T("正在读取本地截图…","Loading local screenshots…"):
            scanError?T("无法读取本地截图，请刷新重试","Unable to read the folder. Refresh to try again."):
            Current==null?T("保存在本机的「截图」文件夹","Saved in the local 截图 folder"):
            (index+1)+"  /  "+shots.Count+T("    ·    按 ← → 切换截图","    ·    Use ← → to browse");
        Type(g,new Rectangle(96,51,Width-370,25),subtitle,body,Muted,false);
        if(Current==null){
            var box=new Rectangle(22,94,Width-44,Height-113);
            Box(g,box,16,Color.White,Edge);
            int cy=box.Top+box.Height/2;
            Emblem(g,Width/2-39,cy-95,78,true);
            string text=!scanned?T("正在加载…","Loading…"):scanError?T("无法访问截图文件夹","Folder unavailable"):T("还没有截图","No screenshots yet");
            Type(g,new Rectangle(40,cy,Width-80,36),text,heading,Ink,true);
            if(scanned)Type(g,new Rectangle(40,cy+39,Width-80,32),scanError?
                T("请检查本地文件夹权限，然后点击刷新。","Check folder permissions, then select Refresh."):
                T("在 VR 工具栏选择「截图」，新画面会自动出现在这里。","Choose Screenshot on the VR toolbar. New captures appear here automatically."),
                body,Muted,true);
            return;
        }
        Box(g,card,16,Color.White,Edge);
        Box(g,image,10,Matte,Matte);
        if(preview!=null)Picture(g,preview,image,false);
        else Type(g,image,Current.Failed?T("无法预览这张截图，文件已损坏或尺寸过大","Preview unavailable. This PNG is damaged or too large."):
            T("正在加载…","Loading…"),body,Color.White,true);
        int textWidth=Math.Max(1,open.Left-58);
        Type(g,new Rectangle(42,card.Bottom-65,textWidth,29),Source(Current.Label),heading,Ink,false);
        string measure=Current.Pixels.IsEmpty?"":"    ·    "+Current.Pixels.Width+" × "+Current.Pixels.Height;
        long bytes=Current.Bytes;
        string size=bytes<1048576?(bytes/1024d).ToString("0.#")+" KB":(bytes/1048576d).ToString("0.##")+" MB";
        string details=Current.Taken.ToString("yyyy-MM-dd   HH:mm:ss",CultureInfo.InvariantCulture)+measure+"    ·    PNG    ·    "+size;
        Type(g,new Rectangle(42,card.Bottom-36,textWidth,24),details,body,Muted,false);
        Box(g,strip,16,Color.White,Edge);
        for(int i=first;i<Math.Min(shots.Count,first+slots);i++){
            var r=Thumbnail(i);
            Color border=i==index?Accent:i==over?C(0x73bdb1):Edge;
            Box(g,r,11,border,border);
            r.Inflate(-2,-2);
            Box(g,r,9,Color.White,Color.White);
            r.Inflate(-2,-2);
            Box(g,r,7,Ground,Ground);
            if(shots[i].Thumb!=null)Picture(g,shots[i].Thumb,r,true);
            else Type(g,r,shots[i].Failed?"—":"…",body,Muted,true);
        }
    }
}

internal static class GalleryShell {
    [DllImport("shell32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern int SHParseDisplayName(string path,IntPtr context,out IntPtr id,uint flags,IntPtr attributes);
    [DllImport("shell32.dll",ExactSpelling=true)]
    static extern int SHOpenFolderAndSelectItems(IntPtr id,uint count,IntPtr children,uint flags);
    public static void SelectFile(string path){
        IntPtr id;
        Marshal.ThrowExceptionForHR(SHParseDisplayName(path,IntPtr.Zero,out id,0,IntPtr.Zero));
        try{Marshal.ThrowExceptionForHR(SHOpenFolderAndSelectItems(id,0,IntPtr.Zero,0));}
        finally{Marshal.FreeCoTaskMem(id);}
    }
}
