import java.nio.file.*;
class JobTest {
    static Path dir;
    static void publish(String body)throws Exception{
        Files.writeString(dir.resolve("new.tsv"),body+"\n");
        Files.move(dir.resolve("new.tsv"),dir.resolve("status.tsv"),StandardCopyOption.REPLACE_EXISTING,StandardCopyOption.ATOMIC_MOVE);
    }
    public static void main(String[] args)throws Exception{
        dir=Path.of(args[1]);if(!dir.getFileName().toString().equals("store"))throw new Error();
        publish("busy\t31\t处理中");Thread.sleep(450);
        if(args[0].equals("sync")&&args.length==2){publish("ok\t100\t已更新");return;}
        if(args[0].equals("download")&&args.length==4&&args[2].equals("org.test")&&args[3].equals("a".repeat(64))){
            publish("error\t-1\t测试失败");System.exit(11);
        }
        throw new Error();
    }
}
