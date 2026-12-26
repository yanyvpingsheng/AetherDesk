import java.io.*;
import java.net.*;
import java.nio.channels.*;
import java.nio.charset.*;
import java.nio.file.*;
import java.security.*;
import java.security.cert.X509Certificate;
import java.time.*;
import java.util.*;
import java.util.jar.*;
import java.util.regex.*;
import java.util.zip.*;
import javax.net.ssl.HttpsURLConnection;
import static java.nio.charset.StandardCharsets.UTF_8;
import static java.nio.file.StandardCopyOption.*;

public class Store {
    static final String PIN="43238d512c1e5eb2d6569f4a3afbf5523418b82e0a3ed1552770abb9a9c9ccab";
    static final String SOURCE="https://f-droid.org/repo";
    static final String[] REPOS={SOURCE,"https://ftp.fau.de/fdroid/repo","https://ftp.gwdg.de/pub/android/fdroid/repo","https://mirror.cyberbits.eu/fdroid/repo"};
    static final long INDEX_LIMIT=240L<<20;
    static final long FRESHNESS=Duration.ofDays(30).toMillis();
    static final String[] ZH={"zh-CN","zh-Hans","zh_CN","zh_Hans","zh-rCN","zh-Hans-CN","zh","zh-TW","zh-Hant","zh-HK","en-US","en","en-GB"};
    static final String[] EN={"en-US","en","en-GB"};
    // Prefer the verified headset profile. The offline catalogue defaults to Android 12L.
    static final int SDK=Integer.parseInt(System.getenv().getOrDefault("AETHERDESK_SESSION_SDK","32"));
    static final List<String> ABIS=List.of(System.getenv().getOrDefault("AETHERDESK_SESSION_ABIS","arm64-v8a,armeabi-v7a,armeabi").split(","));
    static Path folder;
    static String operation;
    static final HexFormat HEX=HexFormat.of();
    static final Pattern UNSAFE=Pattern.compile("[\\p{Cc}\\p{Cf}\\p{Zl}\\p{Zp}\\s]+");
    static class Problem extends IOException {Problem(String text){super(text);}}
    static void require(boolean b,String message)throws Problem {if(!b)throw new Problem(message);}
    static String clean(String s){return UNSAFE.matcher(s).replaceAll(" ").trim();}
    static MessageDigest digest()throws Exception{return MessageDigest.getInstance("SHA-256");}
    static void replace(Path t,Path f)throws Exception {
        for(int i=0;;i++)try{Files.move(t,f,ATOMIC_MOVE,REPLACE_EXISTING);return;}
        catch(FileSystemException e){if(i>5)throw e;Thread.sleep(40);}
    }
    static void write(String key,String body)throws Exception{
        Path tmp=Files.createTempFile(folder,"save-",".tmp");
        try{Files.writeString(tmp,body,UTF_8);replace(tmp,folder.resolve(key));}finally{Files.deleteIfExists(tmp);}
    }
    static void status(String state,int percent,String msg)throws Exception{
        write("status.tsv",state+"\t"+percent+"\t"+clean(msg)+"\n");
    }
    static void busy(int percent,String msg)throws Exception{status("busy",percent,msg);}

    // Strict JSON parser with bounded recursion. Only a single package is
    // materialized at a time, keeping the heap independent of repository size.
    static final class Json {
        final Reader input;
        final char[] data=new char[32768];
        int pos,n,token;
        Json(InputStream in)throws Exception {input=new InputStreamReader(in,UTF_8.newDecoder());next();}
        void next()throws Exception{if(pos>=n){n=input.read(data);pos=0;if(n<=0){token=-1;return;}}token=data[pos++];}
        void ws()throws Exception{while(token==' '||token=='\t'||token=='\n'||token=='\r')next();}
        boolean take(int c)throws Exception{ws();if(token!=c)return false;next();return true;}
        void expect(int c)throws Exception{require(take(c),"应用目录格式错误");}
        String string()throws Exception{
            expect('"');StringBuilder out=new StringBuilder();
            while(token!='"'){
                require(token>=32&&out.length()<8000000,"目录文本格式错误");
                if(token!='\\'){out.append((char)token);next();continue;}
                next();
                switch(token){
                    case 'r','t','n','b','f' -> out.append(' ');
                    case '"','\\','/' -> out.append((char)token);
                    case 'u' -> {int v=0;for(int i=0;i<4;i++){next();int z=Character.digit(token,16);require(z>=0,"编码错误");v=16*v+z;}out.append((char)v);}
                    default -> throw new Problem("目录转义格式错误");
                }
                next();
            }
            next();return out.toString();
        }
        String key()throws Exception{String k=string();expect(':');return k;}
        Object value(int depth)throws Exception{
            require(depth<50,"目录层数过多");
            if(take('{')){
                Map<String,Object> values=new LinkedHashMap<>();
                if(take('}'))return values;
                do{String k=key();require(!values.containsKey(k),"重复目录字段");values.put(k,value(depth+1));}while(take(','));
                expect('}');return values;
            }
            if(take('[')){
                List<Object> values=new ArrayList<>();
                if(take(']'))return values;
                do{values.add(value(depth+1));}while(take(','));expect(']');return values;
            }
            if(token=='"')return string();
            StringBuilder b=new StringBuilder();
            while(token>32&&token!=','&&token!='}'&&token!=']'){require(b.length()<128,"异常数值");b.append((char)token);next();}
            String item=b.toString();require(!item.isEmpty(),"缺少目录字段");return item;
        }
        void end()throws Exception{ws();require(token==-1,"目录包含多余内容");}
    }
    @SuppressWarnings("unchecked") static Map<String,Object> map(Object x){return x instanceof Map?(Map<String,Object>)x:Map.of();}
    static List<?> list(Object x){return x instanceof List?(List<?>)x:List.of();}
    static String get(Map<String,Object> m,String k){return (m.get(k) instanceof String s)?s:"";}
    static long number(Map<String,Object> m,String k,long fallback){try{return Long.parseLong(get(m,k));}catch(Exception e){return fallback;}}
    static String localized(Object x,String[] languages){
        var l=map(x);for(String lang:languages){String s=get(l,lang);if(!s.isBlank())return clean(s);}
        if(languages==EN)return "";
        for(String k:l.keySet())if(!get(l,k).isBlank())return clean(get(l,k));
        return x instanceof String s?clean(s):"";
    }

    record Entry(long when,long size,String sha) {}
    static Entry verify(Path file)throws Exception{
        try(JarFile jar=new JarFile(file.toFile(),true)){
            var e=jar.getJarEntry("entry.json");
            require(e!=null&&e.getSize()>0&&e.getSize()<=1048576,"未找到官方目录签名");
            require(jar.stream().filter(k->k.getName().equals("entry.json")).count()==1,"签名条目重复");
            byte[] bytes;
            try(var in=jar.getInputStream(e)){bytes=in.readNBytes(1048577);}
            require(bytes.length==e.getSize(),"签名条目长度异常");
            CodeSigner[] signers=e.getCodeSigners();
            require(signers!=null&&signers.length==1,"未通过官方目录签名校验");
            X509Certificate cert=(X509Certificate)signers[0].getSignerCertPath().getCertificates().get(0);
            require(PIN.equals(HEX.formatHex(digest().digest(cert.getEncoded()))),"仓库签名与 F-Droid 官方证书不符");
            cert.checkValidity();
            Json parser=new Json(new ByteArrayInputStream(bytes));var info=map(parser.value(0));parser.end();
            long time=number(info,"timestamp",0);var idx=map(info.get("index"));
            require(time>0&&time<System.currentTimeMillis()+3600000L,"请检查系统日期和仓库时间");
            long size=number(idx,"size",0);String hash=get(idx,"sha256");
            require(get(idx,"name").equals("/index-v2.json")&&size>0&&size<=INDEX_LIMIT&&hash.matches("[a-f0-9]{64}"),"不支持该仓库格式");
            return new Entry(time,size,hash);
        }catch(SecurityException e){throw new Problem("目录签名错误，已停止");}
    }
    static class Limited extends FilterInputStream{
        long remaining;
        Limited(InputStream in,long limit){super(in);remaining=limit;}
        @Override public int read()throws IOException{int v=super.read();if(v!=-1&&--remaining<0)throw new Problem("目录长度异常");return v;}
        @Override public int read(byte[] b,int off,int len)throws IOException{int n=super.read(b,off,len);if(n>0&&(remaining-=n)<0)throw new Problem("目录长度异常");return n;}
    }
    record App(String pkg,String name,String summary,String version,long size,String hash,String categories,String license,String apk,String english,String englishSummary,long code,int rank){
        String line(){return String.join("\t",pkg,name,summary,version,Long.toString(size),hash,categories,license,apk,english,englishSummary)+"\n";}
    }
    static final Pattern PACKAGE=Pattern.compile("[A-Za-z][A-Za-z0-9_]*(?:\\.[A-Za-z][A-Za-z0-9_]*)+");
    static final Pattern FILE=Pattern.compile("/[A-Za-z0-9_][A-Za-z0-9_.-]{1,310}\\.apk");
    static final Pattern HASH=Pattern.compile("[a-f0-9]{64}");
    static App choose(String pkg,Map<String,Object> record){
        if(!PACKAGE.matcher(pkg).matches())return null;
        var meta=map(record.get("metadata"));
        String preferred=get(meta,"preferredSigner");
        var variants=map(record.get("versions"));
        App best=null;
        for(var pair:variants.entrySet()){
            var version=map(pair.getValue());var file=map(version.get("file"));var manifest=map(version.get("manifest"));var sdk=map(manifest.get("usesSdk"));
            if(!list(version.get("releaseChannels")).isEmpty()||map(version.get("antiFeatures")).containsKey("KnownVuln"))continue;
            if(number(sdk,"minSdkVersion",Integer.MAX_VALUE)>SDK||number(manifest,"maxSdkVersion",999)<SDK)continue;
            var nativecode=list(manifest.get("nativecode"));int abi=0;
            if(!nativecode.isEmpty()){abi=-1;for(int i=0;i<ABIS.size();i++)if(nativecode.contains(ABIS.get(i))){abi=4-i;break;}if(abi<0)continue;}
            var signer=list(map(manifest.get("signer")).get("sha256"));
            if(signer.isEmpty())continue;
            String fileName=get(file,"name"),sha=get(file,"sha256");
            long size=number(file,"size",0),code=number(manifest,"versionCode",-1);
            if(!HASH.matcher(sha).matches()||!sha.equals(pair.getKey())||!FILE.matcher(fileName).matches()||fileName.contains("..")||size<=0||size>(4L<<30)||code<0)continue;
            int rank=abi+(signer.contains(preferred)?10:0);
            if(best!=null&&(code<best.code||code==best.code&&rank<=best.rank))continue;
            String name=localized(meta.get("name"),ZH),en=localized(meta.get("name"),EN);
            if(name.isEmpty())name=pkg;if(en.isEmpty())en=name;
            String summary=localized(meta.get("summary"),ZH);
            if(summary.isEmpty())summary=en;
            StringJoiner cat=new StringJoiner(",");for(Object c:list(meta.get("categories")))if(c instanceof String s)cat.add(clean(s));
            String title=clean(get(manifest,"versionName"));if(title.isEmpty())title=""+code;
            String englishSummary=localized(meta.get("summary"),EN);
            best=new App(pkg,name,summary,title,size,sha,cat.toString(),clean(get(meta,"license")),fileName.substring(1),en,englishSummary,code,rank);
        }return best;
    }

    static ArrayList<App> catalog(Path gz,Entry entry,String find)throws Exception{
        require(entry.when>=System.currentTimeMillis()-FRESHNESS,"仓库目录已过期，请刷新");
        require(Files.size(gz)<=INDEX_LIMIT,"本地目录长度异常");
        MessageDigest md=digest();
        ArrayList<App> apps=new ArrayList<>();
        try(var raw=Files.newInputStream(gz);var in=new GZIPInputStream(raw,65536);var limited=new Limited(in,entry.size);var hashed=new DigestInputStream(limited,md)){
            Json p=new Json(hashed);
            boolean repoSeen=false,packagesSeen=false;
            p.expect('{');
            do{
                String k=p.key();
                if(k.equals("repo")){
                    require(!repoSeen,"重复仓库字段");repoSeen=true;
                    var repo=map(p.value(0));
                    require(SOURCE.equals(get(repo,"address"))&&number(repo,"timestamp",0)==entry.when,"仓库来源或日期异常");
                }else if(k.equals("packages")){
                    require(!packagesSeen,"重复应用字段");packagesSeen=true;
                    p.expect('{');HashSet<String> seen=new HashSet<>();
                    do{
                        String pkg=p.key();
                        require(seen.add(pkg),"重复包名");
                        var record=map(p.value(0));
                        if(find==null||pkg.equals(find)){
                            App a=choose(pkg,record);
                            if(a!=null)apps.add(a);
                        }
                    }while(p.take(','));
                    p.expect('}');
                }else p.value(0);
            }while(p.take(','));
            p.expect('}');p.end();
            require(repoSeen&&packagesSeen,"缺少目录数据");
            require(limited.remaining==0&&entry.sha.equals(HEX.formatHex(md.digest())),"目录完整性校验失败，请重新同步");
        }
        apps.sort(Comparator.comparing(App::english,String.CASE_INSENSITIVE_ORDER).thenComparing(App::pkg));
        return apps;
    }
    static URLConnection open(String name,int attempt)throws Exception{
        URL u=new URI(name).toURL();
        String env=System.getenv("HTTPS_PROXY");if(env==null)env=System.getenv("https_proxy");
        Proxy proxy=null;
        if(env!=null&&!env.isBlank()){
            try{
                URI x=new URI(env);
                if("http".equalsIgnoreCase(x.getScheme())&&x.getPort()>0&&x.getHost()!=null)
                    proxy=new Proxy(Proxy.Type.HTTP,new InetSocketAddress(x.getHost(),x.getPort()));
            }catch(Exception ignored){}
        }
        HttpsURLConnection c=(HttpsURLConnection)(proxy==null?u.openConnection():u.openConnection(proxy));
        c.setInstanceFollowRedirects(false);c.setConnectTimeout(8500);c.setReadTimeout(18000);
        c.setRequestProperty("User-Agent","Quest-Desk/1.0 (F-Droid compatible)");
        c.setRequestProperty("Accept-Encoding",name.endsWith(".json")?"gzip":"identity");
        int code=c.getResponseCode();
        if(code!=200){c.disconnect();throw new IOException("HTTP "+code);}
        return c;
    }
    static boolean validApk(Path f,App a)throws Exception{
        if(!Files.isRegularFile(f,LinkOption.NOFOLLOW_LINKS)||Files.size(f)!=a.size)return false;
        MessageDigest md=digest();
        try(var in=new DigestInputStream(Files.newInputStream(f),md)){in.transferTo(OutputStream.nullOutputStream());}
        return a.hash.equals(HEX.formatHex(md.digest()));
    }
    static void fetch(String url,Path file,long size,String expected,boolean gzip,String msg,int start,int range,int attempt)throws Exception{
        busy(start,msg);
        HttpsURLConnection c=(HttpsURLConnection)open(url,attempt);
        try{
            long limit=size>0?size:2097152;
            boolean unpack="gzip".equalsIgnoreCase(c.getContentEncoding());
            if(!unpack&&c.getContentLengthLong()>0)require(c.getContentLengthLong()<=limit,"下载文件过大");
            MessageDigest md=digest();long sum=0;long last=0;
            try(var net=c.getInputStream(); InputStream in=unpack?new GZIPInputStream(net,65536):net;
                 var disk=Files.newOutputStream(file,StandardOpenOption.TRUNCATE_EXISTING,StandardOpenOption.WRITE);
                 OutputStream out=gzip?new GZIPOutputStream(disk,65536):disk){
                byte[] b=new byte[65536];int n;
                while((n=in.read(b))!=-1){
                    sum+=n;require(sum<=limit,"文件长度与官方仓库不符");
                    md.update(b,0,n);out.write(b,0,n);
                    long now=System.nanoTime();
                    if(size>0&&now-last>300000000L){busy(start+(int)(sum*range/size),msg);last=now;}
                }
            }
            require(sum>0&&(size<=0||sum==size),"下载不完整");
            require(expected==null||expected.equals(HEX.formatHex(md.digest())),"下载文件未通过 SHA-256 校验");
        }finally{c.disconnect();}
    }
    static void publish(List<App> apps,Entry e)throws Exception{
        require(!apps.isEmpty(),"未找到兼容的应用");
        var rows=new StringBuilder();
        apps.forEach(a->rows.append(a.line()));
        String date=Instant.ofEpochMilli(e.when).atZone(ZoneOffset.UTC).toLocalDate().toString();
        write("catalog.tsv",rows.toString());write("index-time.txt",date+"\n");
        status("ok",100,"已同步 "+apps.size()+" 款应用");
    }
    static void sync()throws Exception{
        Path e=folder.resolve("entry.jar"),g=folder.resolve("index-v2.json.gz");
        Entry prior=null;
        if(Files.isRegularFile(e)){
            try{prior=verify(e);}catch(Exception ex){System.err.println("Previous entry unavailable: "+ex);}
        }
        Exception problem=null;
        for(int i=0;i<REPOS.length;i++){
            Path tmp=Files.createTempFile(folder,"entry-",".tmp"),body=Files.createTempFile(folder,"repo-",".tmp");
            try{
                fetch(REPOS[i]+"/entry.jar",tmp,0,null,false,"获取官方签名"+(i>0?" · 镜像 "+i:""),2,1,i);
                Entry current=verify(tmp);
                require(current.when>=System.currentTimeMillis()-FRESHNESS,"仓库目录已过期");
                require(prior==null||current.when>=prior.when,"镜像目录版本较旧，保留原目录");
                if(prior!=null&&prior.sha.equals(current.sha)&&Files.isRegularFile(g)){
                    try{
                        busy(90,"校验缓存目录");var list=catalog(g,current,null);publish(list,current);return;
                    }catch(Exception bad){System.err.println("Refreshing local index: "+bad);}
                }
                fetch(REPOS[i]+"/index-v2.json",body,current.size,current.sha,true,"同步 F-Droid 目录"+(i>0?" · 镜像 "+i:""),5,80,i);
                busy(89,"检查安卓版本和处理器支持");
                var list=catalog(body,current,null);
                require(!list.isEmpty(),"没有可用的安卓应用");
                busy(97,"更新应用列表");
                replace(body,g);replace(tmp,e);
                publish(list,current);return;
            }catch(Exception ex){System.err.println("Mirror "+i+" sync: "+ex);problem=ex;}
            finally{Files.deleteIfExists(tmp);Files.deleteIfExists(body);}
        }
        if(problem instanceof Problem p)throw p;
        throw new Problem("无法同步 F-Droid，请检查网络后重试");
    }
    static void download(String pkg,String expected)throws Exception{
        require(PACKAGE.matcher(pkg).matches()&&HASH.matcher(expected).matches(),"应用参数无效");
        busy(1,"复核官方目录与签名");
        Path entry=folder.resolve("entry.jar"),gz=folder.resolve("index-v2.json.gz");
        require(Files.isRegularFile(entry)&&Files.isRegularFile(gz),"请先刷新商店目录");
        Entry e=verify(entry);
        var selection=catalog(gz,e,pkg);
        require(selection.size()==1&&selection.get(0).hash.equals(expected),"应用版本已变化，请重新选择");
        App a=selection.get(0);
        Path dir=folder.resolve("apk");Files.createDirectories(dir);
        require(Files.isDirectory(dir,LinkOption.NOFOLLOW_LINKS),"下载目录不可用");
        Path apk=dir.resolve(a.hash+".apk");
        if(validApk(apk,a)){status("ok",100,"已核验本地安装包");return;}
        require(Files.getFileStore(dir).getUsableSpace()>a.size+1048576,"电脑存储空间不足");
        Exception problem=null;
        for(int i=0;i<REPOS.length;i++){
            Path temp=Files.createTempFile(dir,"apk-",".tmp");
            try{
                fetch(REPOS[i]+"/"+a.apk,temp,a.size,a.hash,false,"下载 "+a.name+(i>0?" · 镜像 "+i:""),5,92,i);
                busy(98,"校验安装包");
                require(validApk(temp,a),"安装包内容校验失败");
                replace(temp,apk);status("ok",100,"下载完成，已通过 SHA-256 校验");return;
            }catch(Exception ex){System.err.println("Mirror "+i+" download: "+ex);problem=ex;}
            finally{Files.deleteIfExists(temp);}
        }
        if(problem instanceof Problem p)throw p;
        throw new Problem("文件下载失败，请刷新目录或检查网络");
    }
    public static void main(String[] args) {
        if(args.length<2){System.exit(2);return;}
        System.setProperty("java.net.useSystemProxies","true");
        folder=Paths.get(args[1]).toAbsolutePath().normalize();operation=args[0];
        int exit=0;
        try{
            Files.createDirectories(folder);
            try(FileChannel channel=FileChannel.open(folder.resolve("store.lock"),StandardOpenOption.CREATE,StandardOpenOption.WRITE);
                var lock=channel.tryLock()){
                if(lock==null){System.exit(3);return;}
                try{
                    if(operation.equals("sync")&&args.length==2)sync();
                    else if(operation.equals("download")&&args.length==4)download(args[2],args[3].toLowerCase(Locale.ROOT));
                    else throw new Problem("无效的商店操作");
                }catch(Exception err){
                    err.printStackTrace(System.err);
                    status("error",0,err instanceof Problem?err.getMessage():"商店操作失败，请检查网络及存储空间");
                    exit=1;
                }
            }
        }catch(Exception fatal){fatal.printStackTrace(System.err);exit=2;}
        System.exit(exit);
    }
}
