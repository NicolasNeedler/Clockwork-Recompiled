using System;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using System.Security.Cryptography;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Text;
using System.Text.RegularExpressions;

sealed class Launcher : Form {
    static readonly string root = Path.GetDirectoryName(Application.ExecutablePath);
    static readonly string data = Path.Combine(root,"Player");
    static readonly string pointer = Path.Combine(data,"current.txt");
    static readonly string[] code = {"en","ru","jp"};
    static readonly string[] label = {"English","Russian","Japanese"};
    static readonly string[] hashes = {
        "20864126dde39a5da4bb679626770404cf5c9239b38b2d6ec05e1b8104e14420",
        "f4bce4f1ea2e10439a8f09db9f403403ebece952ebe762e4c90fd4ef36f5b018",
        "5136488c9e87fcff6cec6fce3660c9e07a0909866a1e40336a4f9a93486b3b98"};
    static readonly string[] crc = {"7bad4b71","9042cc0d","cbcd0dad"};
    static readonly Encoding utf = new UTF8Encoding(false);
    static string Hash(string path) {
        using(var h=SHA256.Create())using(var f=File.OpenRead(path))
            return BitConverter.ToString(h.ComputeHash(f)).Replace("-","").ToLowerInvariant();
    }
    static int Check(string path) {
        if(!File.Exists(path))throw new IOException("File not found. Select an extracted .sfc or .smc image.");
        long n=new FileInfo(path).Length;
        if(n==3276800 || n==3145728){
            int id=Array.IndexOf(hashes,Hash(path));
            if(id>=0)return id;
        }
        throw new InvalidDataException("Unsupported image: "+Path.GetFileName(path)+". Use a matching headerless JP, EN or RU image. See Readme.txt.");
    }
    readonly Label state = new Label(), detail = new Label();
    readonly Button select = new Button(), play = new Button();
    readonly ProgressBar bar = new ProgressBar();
    string active,work,log;
    bool busy;
    int high;
    readonly object gate=new object();
    static Color gold=Color.FromArgb(245,201,119);
    Label TextAt(Label l,string text,int top,int height,int size,Color ink) {
        l.Text=text;l.SetBounds(32,top,514,height);l.ForeColor=ink;
        l.Font=new Font("Segoe UI",size);Controls.Add(l);return l;
    }
    void ButtonAt(Button b,string text,int x,bool primary) {
        b.Text=text;b.SetBounds(x,265,239,45);b.FlatStyle=FlatStyle.Flat;
        b.FlatAppearance.BorderColor=gold;b.BackColor=primary?gold:BackColor;
        b.ForeColor=primary?BackColor:gold;b.Font=new Font("Segoe UI",11,FontStyle.Bold);
        Controls.Add(b);
    }
    public Launcher(){
        Text="Clockwork Recompiled"; StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        BackColor=Color.FromArgb(20,21,26);ClientSize=new Size(572,343);
        TextAt(new Label(),"CLOCKWORK   /   RECOMPILED                                  1.0   RC2",26,30,11,gold);
        TextAt(state,"Choose your game",68,50,21,Color.White);
        TextAt(detail,"Select one or more local ROM files (.sfc or .smc).\nPreparation runs offline. Your originals stay untouched.",127,90,11,Color.Gainsboro);
        bar.SetBounds(34,220,504,6);Controls.Add(bar);
        ButtonAt(select,"SELECT ROM FILES",34,true);ButtonAt(play,"PLAY",299,false);
        select.Click+=(s,e)=>Choose();play.Click+=(s,e)=>Play();
        play.Enabled=false;AcceptButton=select;
        FormClosing+=(s,e)=>{if(busy)e.Cancel=true;};
        Shown+=(s,e)=>StartHere();
    }
    void StartHere(){
        try{
            Directory.CreateDirectory(data);
            if(!File.Exists(pointer))return;
            string id=File.ReadAllText(pointer).Trim();
            if(!Regex.IsMatch(id,"^[a-f0-9]{32}$"))throw new IOException("Invalid player folder reference.");
            active=Path.Combine(data,id);
            if(!Directory.Exists(active))throw new IOException("Your Player folder is incomplete. Restore it from backup.");
            var installed=Installed();
            if(installed.Count==0 || !File.Exists(Path.Combine(active,"Clockwork.exe")) ||
                !File.Exists(Path.Combine(active,"SDL2.dll")) || !File.Exists(Path.Combine(active,"images.txt")) ||
                File.ReadAllText(Path.Combine(active,"images.txt"))!=String.Join(",",installed.Keys.OrderBy(i=>i).Select(i=>code[i])))
                throw new IOException("Installation incomplete. Select the missing images to repair it.");
            select.Text="ADD LANGUAGE";play.Enabled=true;AcceptButton=play;
            state.Text="Ready to play";detail.Text="Installed: "+String.Join(", ",installed.Keys.Select(i=>label[i]))+
                "\nSelect another ROM to add a language and keep your saves.";
            if(!Application.ExecutablePath.EndsWith("Add Language.exe",StringComparison.OrdinalIgnoreCase) && (ModifierKeys & Keys.Shift)==0)Play();
        }catch(Exception e){Error(e);}
    }
    Dictionary<int,string> Installed(){
        var inputs=new Dictionary<int,string>();
        if(active!=null)for(int i=0;i<3;i++){
            string f=Path.Combine(active,code[i]+".sfc");
            if(File.Exists(f))inputs[i]=f;
        }
        return inputs;
    }
    void Error(Exception e){
        busy=false;select.Enabled=true;play.Enabled=active!=null && File.Exists(Path.Combine(active,"Clockwork.exe"));
        state.Text="Could not continue";
        var error=e as AggregateException;
        detail.Text=error!=null?error.Flatten().InnerExceptions[0].Message:e.GetBaseException().Message;
        if(log!=null && File.Exists(log)){
            try{File.AppendAllText(log,"\r\n"+e.ToString());}catch(IOException){}catch(UnauthorizedAccessException){}
            detail.Text+="\nSee Player\\setup.log for details.";
        }
        bar.Value=0;
    }
    async void Play(){
        if(busy||active==null)return;
        if(!File.Exists(Path.Combine(active,"images.txt")) || File.ReadAllText(Path.Combine(active,"images.txt"))!=String.Join(",",Installed().Keys.OrderBy(i=>i).Select(i=>code[i]))){
            Error(new IOException("A game file is missing. Select your ROM again to restore it."));return;
        }
        try{
            foreach(var pair in Installed())if(Check(pair.Value)!=pair.Key)throw new IOException("Image name mismatch.");
            busy=true;Hide();
            using(var game=Process.Start(new ProcessStartInfo(Path.Combine(active,"Clockwork.exe")){WorkingDirectory=active,UseShellExecute=false,CreateNoWindow=true})){
                await Task.Run(()=>game.WaitForExit());
                if(game.ExitCode!=0)throw new IOException("Game stopped. Restore the Player folder or select your ROM again.");
            }
            busy=false;Close();
        }catch(Exception e){Show();Error(e);}
    }
    void Progress(int n,string msg){
        BeginInvoke((Action)(()=>{if(n<high)return;high=n;bar.Value=n;detail.Text=msg;}));
    }
    async void Choose(){
        if(busy)return;
        using(var dialog=new OpenFileDialog{Title="Choose one or more Clock Tower images",Multiselect=true,
            Filter="SNES images (*.sfc, *.smc)|*.sfc;*.smc|All files (*.*)|*.*",CheckFileExists=true,RestoreDirectory=true}){
            if(dialog.ShowDialog(this)!=DialogResult.OK)return;
            try{
                var inputs=Installed();
                foreach(string path in dialog.FileNames)inputs[Check(path)]=path;
                foreach(var pair in inputs)if(Check(pair.Value)!=pair.Key)throw new IOException("Image name mismatch.");
                if(inputs.Count==0)throw new IOException("Select at least one ROM.");
                busy=true;select.Enabled=play.Enabled=false;high=0;state.Text="Preparing your game";
                detail.Text="Checking local tools...";bar.Value=1;
                await Task.Run(()=>Build(inputs));
                busy=false;Play();
            }catch(Exception e){Error(e);}
        }
    }
    void Run(string cwd,string exe,string args,string task){
        var info=new ProcessStartInfo(Path.Combine(cwd,exe),args){UseShellExecute=false,WorkingDirectory=cwd,
            RedirectStandardOutput=true,RedirectStandardError=true,CreateNoWindow=true};
        info.EnvironmentVariables["PATH"]=Path.Combine(work,"bin")+";"+Environment.SystemDirectory+";"+Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        info.EnvironmentVariables["TEMP"]=info.EnvironmentVariables["TMP"]=work;
        foreach(string key in new[]{"CPATH","LIBRARY_PATH","C_INCLUDE_PATH","CFLAGS","LDFLAGS","PYTHONPATH","PYTHONHOME","CT_PAUSE_PROBE"})info.EnvironmentVariables.Remove(key);
        using(var p=new Process{StartInfo=info}){
            var output=new StringBuilder();
            DataReceivedEventHandler write=(s,e)=>{if(e.Data!=null)lock(output)output.AppendLine(e.Data);};
            p.OutputDataReceived+=write;p.ErrorDataReceived+=write;
            p.Start();p.BeginOutputReadLine();p.BeginErrorReadLine();
            if(!p.WaitForExit(240000)){p.Kill();throw new IOException(task+" timed out.");}
            p.WaitForExit();
            lock(gate)File.AppendAllText(log,task+" ["+p.ExitCode+"]\r\n"+output.ToString());
            if(p.ExitCode!=0)throw new IOException(task+" failed. Check free space and extract to a short writable path.");
        }
    }
    void Build(Dictionary<int,string> inputs){
        string id=Guid.NewGuid().ToString("N");
        string dest=Path.Combine(data,id);
        work=Path.Combine(data,"tmp-"+id.Substring(0,8));
        if(root.Length>110)throw new IOException("Please extract to a shorter path, for example C:\\Games\\Clockwork.");
        log=Path.Combine(data,"setup.log");File.WriteAllText(log,"Clockwork 1.0 RC2\r\n");
        string tools=Path.Combine(root,"Tools.zip");
        if(!File.Exists(tools)||Hash(tools)!="831d4cce2b96fb90e00d4c8fcb4c6357bab1ee594efbe55c09c936878e9b2213")throw new IOException("Tools.zip is missing or damaged. Extract the complete download again.");
        Progress(6,"Unpacking the offline tools...");
        ZipFile.ExtractToDirectory(tools,work);
        Directory.CreateDirectory(dest);
        string runtime="cli/_internal/framework/runner/src";
        var files=new List<string>{"host/host.c","host/clock_beam.c","host/ct_ppu.c","host/game_rtl.c"};
        foreach(string unit in "common_cpu_infra common_rtl widescreen recomp_hw framedump state_dump host_paths sha256 crc32 snapshot_guard cpu_state program_module rom_patch generic_frame_driver cpu_trace audio_trace ppu_dma_trace execution_mode mod_audio guarded_patch util snes_runahead host_report".Split(' '))
            files.Add(runtime+"/"+unit+".c");
        foreach(string f in Directory.GetFiles(Path.Combine(work,runtime,"snes"),"*.c"))
            if(Path.GetFileName(f)!="ppu.c")files.Add(runtime+"/snes/"+Path.GetFileName(f));
        string[] ids={"","",""};
        int first=-1;
        foreach(int i in new[]{1,0,2}){
            if(!inputs.ContainsKey(i))continue;
            string lang=code[i],gen="gen-"+lang;
            Progress(12,"Preparing "+label[i]+" from your local image...");
            string image=Path.Combine(work,lang+".sfc");
            File.Copy(inputs[i],image);
            if(Check(image)!=i)throw new IOException("Image verification failed.");
            Run(work,@"cli\snesrecomp.exe","generate --rom "+lang+".sfc --cfg-dir host --out-dir "+gen+" --no-host-root-scan --expected-crc32 "+crc[i]+" --expected-sha256 "+hashes[i],"Preparing "+label[i]);
            File.Move(image,Path.Combine(dest,lang+".sfc"));
            if(first<0){
                first=i;ids[i]="main";
                foreach(string f in Directory.GetFiles(Path.Combine(work,gen),"*.c"))files.Add(gen+"/"+Path.GetFileName(f));
            }else{
                ids[i]=lang;
                foreach(string f in Directory.GetFiles(Path.Combine(work,gen),"*.c")){
                    string unit=Path.GetFileName(f);
                    if(unit=="dispatch_v2.c"||unit=="module_v2.c"){
                        string s=File.ReadAllText(f).Replace("\"main\"","\""+lang+"\"");
                        foreach(string symbol in new[]{"g_program_module","g_dispatch_table","g_ram_routine_guard","snes_program_module_register_generated"})s=s.Replace(symbol,lang+"_"+symbol);
                        File.WriteAllText(f,s,utf);files.Add(gen+"/"+unit);
                    }else if(Hash(f)!=Hash(Path.Combine(work,"gen-"+code[first],unit)))throw new IOException("Incompatible compiled images.");
                }
            }
        }
        File.WriteAllText(Path.Combine(work,"host/installed.h"),"#define PRIMARY "+first+"\nstatic const char *ids[]={\""+String.Join("\",\"",ids)+"\"};\n",utf);
        string compiler=@"bin\clang-23.exe";
        string target="--target=x86_64-w64-mingw32 ";
        string flags=target+"-O2 -DNDEBUG -ffunction-sections -fdata-sections -DSDL_MAIN_HANDLED -DSNESRECOMP_REVERSE_DEBUG=0 -Ihost -Isdl -I"+runtime+" -I"+runtime+"/snes -I"+runtime+"/netplay ";
        int count=0;
        var objects=new string[files.Count];
        Parallel.For(0,files.Count,new ParallelOptions{MaxDegreeOfParallelism=Math.Min(Environment.ProcessorCount,6)},i=>{
            objects[i]="part"+i+".o";
            Run(work,compiler,flags+"-c "+files[i]+" -o "+objects[i],"Building "+Path.GetFileName(files[i]));
            int n=Interlocked.Increment(ref count);
            Progress(22+60*n/files.Count,"Building your Windows game  ·  "+n+" / "+files.Count);
        });
        Progress(85,"Linking your game...");
        Run(work,compiler,target+"--rtlib=compiler-rt -fuse-ld=lld -Wl,--gc-sections -s "+String.Join(" ",objects)+" SDL2.a -lkernel32 -luser32 -lgdi32 -lwinspool -lshell32 -lole32 -loleaut32 -luuid -lcomdlg32 -ladvapi32 -o Clockwork.exe","Linking");
        foreach(string f in new[]{"Clockwork.exe","SDL2.dll"})File.Copy(Path.Combine(work,f),Path.Combine(dest,f));
        foreach(string f in Directory.GetFiles(Path.Combine(root,"Notices")))File.Copy(f,Path.Combine(dest,Path.GetFileName(f)));
        Progress(90,"Preparing menu sounds from your image...");
        Run(dest,"Clockwork.exe","--prepare","Menu preparation");
        if(active!=null){
            foreach(string f in Directory.GetFiles(active)){
                string name=Path.GetFileName(f);
                if(Regex.IsMatch(name,@"^(ClockTower-(ru|en|jp)\.(quick|srm)|(language|settings)\.cfg)(\.bak)?$"))
                    File.Copy(f,Path.Combine(dest,name));
            }
        }
        Progress(98,"Finishing setup...");
        File.WriteAllText(Path.Combine(dest,"images.txt"),String.Join(",",inputs.Keys.OrderBy(i=>i).Select(i=>code[i])),utf);
        string next=Path.Combine(data,id+".txt");
        File.WriteAllText(next,id,utf);
        if(File.Exists(pointer))File.Replace(next,pointer,null);else File.Move(next,pointer);
        active=dest;
        // Only remove this invocation's temporary workspace. Never touch a previous game directory.
        try{
            if(Path.GetFullPath(work)==Path.Combine(data,"tmp-"+id.Substring(0,8)) && (File.GetAttributes(work)&FileAttributes.ReparsePoint)==0)
                Directory.Delete(work,true);
        }catch(IOException){}catch(UnauthorizedAccessException){}
        Progress(100,"Starting Clockwork...");
    }
    [STAThread] static void Main(){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        try{
            Directory.CreateDirectory(data);
            using(var guard=new FileStream(Path.Combine(data,"session.lock"),FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None))
                Application.Run(new Launcher());
        }catch(Exception e){MessageBox.Show("Close any running copy first and extract to a writable folder.\n"+e.Message,"Clockwork Recompiled");}
    }
}

