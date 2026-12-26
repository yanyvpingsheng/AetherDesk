using System;
using System.Drawing;
using System.Drawing.Imaging;

namespace QuestPhone {
    // QR Code Model 2, version 5, level M. This single byte-mode segment is
    // ASCII only. All work is in memory; the caller owns the returned bitmap.
    static class Qr {
        const int Size=37, Data=43, Parity=24, Quiet=4;

        public static Bitmap Render(string ascii,int pixels){
            if(ascii==null)throw new ArgumentNullException("ascii");
            if(ascii.Length>2*Data-2)throw new ArgumentException("最多支持 84 个 ASCII 字符。","ascii");
            foreach(char c in ascii)if(c>127)throw new ArgumentException("仅支持 ASCII 字符。","ascii");
            if(pixels<Size+Quiet*2||pixels>4096)throw new ArgumentOutOfRangeException("pixels");

            byte[] words=Encode(ascii);
            int best=int.MaxValue;
            bool[,] selected=null;
            for(int mask=0;mask<8;mask++){
                var matrix=Build(words,mask);
                int score=Penalty(matrix);
                if(score<best){best=score;selected=matrix;}
            }
            // Integer module pitch keeps edges sharp, even for non-multiple dimensions.
            int step=pixels/(Size+Quiet*2), pad=(pixels-step*Size)/2;
            var image=new Bitmap(pixels,pixels,PixelFormat.Format24bppRgb);
            using(var g=Graphics.FromImage(image)){
                g.Clear(Color.White);
                for(int y=0;y<Size;y++)for(int x=0;x<Size;x++)
                    if(selected[x,y])g.FillRectangle(Brushes.Black,pad+x*step,pad+y*step,step,step);
            }
            return image;
        }

        static byte Mul(int a,int b){
            int c=0;
            while(b>0){
                if((b&1)!=0)c^=a;
                b>>=1;
                a<<=1;if(a>=256)a^=0x11d;
            }
            return (byte)c;
        }
        static byte[] Encode(string s){
            // 4 mode bits, 8 length bits, bytes, 4 zero stop bits, alternating pads.
            byte[] data=new byte[2*Data];
            data[0]=(byte)(0x40|(s.Length>>4));
            data[1]=(byte)((s.Length&15)<<4);
            for(int i=0;i<s.Length;i++){
                data[i+1]|=(byte)(s[i]>>4);
                data[i+2]=(byte)((s[i]&15)<<4);
            }
            for(int i=s.Length+2;i<data.Length;i++)data[i]=(byte)(((i-s.Length)%2)==0?0xec:0x11);

            // Two Reed-Solomon blocks over GF(256), each with 43 data and 24 parity bytes.
            var g=new byte[Parity+1];g[0]=1;
            int alpha=1;
            for(int i=0;i<Parity;i++){
                for(int j=i;j>=0;j--)g[j+1]^=Mul(g[j],alpha);
                alpha=Mul(alpha,2);
            }
            var result=new byte[2*(Data+Parity)];
            for(int block=0;block<2;block++){
                byte[] r=new byte[Data+Parity];
                Array.Copy(data,block*Data,r,0,Data);
                for(int i=0;i<Data;i++){
                    result[2*i+block]=data[block*Data+i];
                    for(int j=1;j<=Parity;j++)r[i+j]^=Mul(r[i],g[j]);
                }
                for(int i=Data;i<r.Length;i++)result[2*i+block]=r[i];
            }
            return result;
        }
        static bool Mask(int x,int y,int id){
            int p=x*y,q=x+y;
            switch(id){
                case 0:return q%2==0;
                case 1:return y%2==0;
                case 2:return x%3==0;
                case 3:return q%3==0;
                case 4:return (y/2+x/3)%2==0;
                case 5:return p%2+p%3==0;
                case 6:return (p%2+p%3)%2==0;
                default:return (q%2+p%3)%2==0;
            }
        }
        static bool[,] Build(byte[] words,int mask){
            var result=new bool[Size,Size];
            var reserved=new bool[Size,Size];
            Action<int,int,bool> put=(x,y,dark)=>{
                if(x<0||y<0||x>=Size||y>=Size)return;
                reserved[x,y]=true;result[x,y]=dark;
            };
            Action<int,int> finder=(cx,cy)=>{
                for(int y=-4;y<=4;y++)for(int x=-4;x<=4;x++){
                    int d=Math.Max(Math.Abs(x),Math.Abs(y));
                    put(cx+x,cy+y,d==3||d<=1);
                }
            };
            finder(3,3);finder(Size-4,3);finder(3,Size-4);
            for(int i=8;i<Size-8;i++){put(6,i,i%2==0);put(i,6,i%2==0);}
            for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++)
                put(30+x,30+y,Math.Max(Math.Abs(x),Math.Abs(y))!=1);

            // The two level-M bits are 00, followed by the three mask bits.
            int rem=mask<<10;
            for(int i=14;i>=10;i--)if((rem&(1<<i))!=0)rem^=0x537<<(i-10);
            int format=((mask<<10)|rem)^0x5412;
            for(int i=0;i<15;i++){
                bool bit=(format&(1<<i))!=0;
                if(i<8)put(8,i<6?i:i+1,bit);
                else put(i==8?7:14-i,8,bit);
                if(i<8)put(Size-1-i,8,bit);
                else put(8,Size-15+i,bit);
            }
            put(8,Size-8,true);

            int k=0;bool up=true;
            for(int right=Size-1;right>0;right-=2){
                if(right==6)right--;
                for(int j=0;j<Size;j++)for(int dx=0;dx<2;dx++){
                    int x=right-dx,y=up?Size-1-j:j;
                    if(reserved[x,y])continue;
                    bool bit=k<words.Length*8&&(words[k/8]&(128>>(k%8)))!=0;
                    result[x,y]=bit^Mask(x,y,mask);
                    k++;
                }
                up=!up;
            }
            if(k!=words.Length*8+7)throw new InvalidOperationException("二维码模块数量不符。");
            return result;
        }
        // A strong finder-like cross in the data can cause a phone to align the
        // grid to a false corner. Prefer masks with only the three real crosses.
        static int Run(bool[,] a,ref int x,ref int y,int dx,int dy,bool dark){
            int n=0;
            while(x>=0&&x<Size&&y>=0&&y<Size&&a[x,y]==dark){x+=dx;y+=dy;n++;}
            return n;
        }
        static bool FinderLine(bool[,] a,int x,int y,int dx,int dy){
            int l=x-dx,t=y-dy;
            int left=Run(a,ref l,ref t,-dx,-dy,true);
            int right=Run(a,ref x,ref y,dx,dy,true);
            if(left+right<2)return false;
            int u=Run(a,ref l,ref t,-dx,-dy,false);
            int v=Run(a,ref l,ref t,-dx,-dy,true);
            int w=Run(a,ref x,ref y,dx,dy,false);
            int z=Run(a,ref x,ref y,dx,dy,true);
            int total=u+v+w+z+left+right;
            int low=Math.Min(Math.Min(u,v),Math.Min(w,z)),high=Math.Max(Math.Max(u,v),Math.Max(w,z));
            return total>=6&&low*14>total&&high*14<3*total&&
                Math.Abs((left+right)*14-6*total)<3*total;
        }
        static int Penalty(bool[,] a){
            int score=0,dark=0;
            for(int y=0;y<Size;y++)for(int x=0;x<Size;x++){
                bool bit=a[x,y];
                if(bit)dark++;
                if(bit&&!(x==3&&y==3||x==3&&y==Size-4||x==Size-4&&y==3)&&
                    FinderLine(a,x,y,1,0)&&FinderLine(a,x,y,0,1))score+=1500;
                if(x>0&&y>0&&bit==a[x-1,y]&&bit==a[x,y-1]&&bit==a[x-1,y-1])score+=3;
            }
            for(int dir=0;dir<2;dir++)for(int i=0;i<Size;i++){
                int run=0,pattern=0;bool last=false;
                for(int j=0;j<Size;j++){
                    bool bit=dir==0?a[i,j]:a[j,i];
                    run=bit==last?run+1:1;last=bit;
                    if(run>=5)score+=run==5?3:1;
                    pattern=((pattern<<1)|(bit?1:0))&2047;
                    if(j>=10&&(pattern==0x5d0||pattern==0x05d))score+=40;
                }
            }
            return score+10*(Math.Abs(dark*20-Size*Size*10)/(Size*Size));
        }
    }
}
