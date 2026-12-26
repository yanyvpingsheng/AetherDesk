using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Collections.Generic;

// Render the AetherDesk horizon mark at each native Windows icon size.
static class Badge {
    static byte[] Render(int size) {
        using(var surface = new Bitmap(size,size,PixelFormat.Format32bppArgb))
        using(var g = Graphics.FromImage(surface))
        using(var body=new GraphicsPath())
        using(var glow=new LinearGradientBrush(new Point(38,30),new Point(175,216),Color.FromArgb(123,255,221),Color.FromArgb(58,156,255)))
        using(var front=new LinearGradientBrush(new Point(130,60),new Point(215,210),Color.White,Color.FromArgb(153,195,255)))
        using(var output=new MemoryStream()){
            g.ScaleTransform(size/256f,size/256f);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            body.AddArc(4,4,112,112,180,90);body.AddArc(140,4,112,112,270,90);
            body.AddArc(140,140,112,112,0,90);body.AddArc(4,140,112,112,90,90);body.CloseFigure();
            using(var bg=new LinearGradientBrush(new Point(64,0),new Point(191,246),Color.FromArgb(29,50,92),Color.FromArgb(8,16,37)))g.FillPath(bg,body);
            g.FillPolygon(glow,new[]{new Point(30,203),new Point(113,42),new Point(144,42),new Point(67,203)});
            g.FillPolygon(front,new[]{new Point(134,93),new Point(151,57),new Point(227,203),new Point(187,203)});
            g.FillPolygon(glow,new[]{new Point(83,190),new Point(100,156),new Point(174,139),new Point(188,168)});
            g.FillEllipse(Brushes.White,187,51,19,19);
            surface.Save(output, ImageFormat.Png);
            return output.ToArray();
        }
    }
    public static void Main(){
        int[] sizes={16,24,32,48,64,128,256};
        using(var w=new BinaryWriter(File.Create("AetherDesk.ico"))){
            w.Write((ushort)0);w.Write((ushort)1);w.Write((ushort)sizes.Length);
            int next=6+16*sizes.Length;var images=new List<byte[]>();
            foreach(int size in sizes){
                byte[] png=Render(size);images.Add(png);
                w.Write((byte)size);w.Write((byte)size);w.Write((ushort)0);w.Write((ushort)1);w.Write((ushort)32);
                w.Write(png.Length);w.Write(next);next+=png.Length;
            }
            foreach(var bytes in images)w.Write(bytes);
        }
        File.WriteAllBytes("mark.png",Render(256));
    }
}
