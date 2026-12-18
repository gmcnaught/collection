// PndCeleste: Pinedra's agent for playing Celeste (mono --agent=PKG/PndCeleste.exe Celeste.exe, in the game's folder). Once
// the game's loader runs it loads CelestePatches.dll, beside this file (PortMaster's patches and Pinedra's faster drawing; their options
// are in the game's menu), and removes the overlay's full-size buffer, so the game draws its overlay straight to the screen
// (HiresRenderer.DrawToBuffer). Both on the game's own thread, in place of one update of the scene
using System; using System.Reflection; using System.Threading; using Monocle;
static class PndCeleste {
  static void Log(string s){ Console.Error.WriteLine("PndCeleste: "+s); }
  static void OnGame(Action a){ var done=new ManualResetEvent(false); Exception err=null;
    Engine.OverloadGameLoop=()=>{ Engine.OverloadGameLoop=null; try{ a(); }catch(Exception e){ err=e; } done.Set(); };
    if(!done.WaitOne(60000)) throw new Exception("the game's thread did not answer"); if(err!=null) throw err; }
  static bool IsLoader(){ try{ return Engine.Instance!=null&&Engine.Scene is Celeste.GameLoader; }catch(Exception){ return false; } }
  static void Start(){ try{
    while(Assembly.GetEntryAssembly()==null) Thread.Sleep(50);
    // Engine.Scene reads Engine.Instance, which the game creates after this starts
    for(int i=0;!IsLoader();i++){ if(i>3000){ Log("no GameLoader after 300 s"); return; } Thread.Sleep(100); }
    if(Environment.GetEnvironmentVariable("CEL_PATCH")!="0"){
      var dll=System.IO.Path.Combine(System.IO.Path.GetDirectoryName(typeof(PndCeleste).Assembly.Location),"CelestePatches.dll");
      OnGame(()=>Assembly.LoadFrom(dll).GetType("CelestePatches").GetMethod("Main").Invoke(null,null)); Log("CelestePatches loaded"); }
    if(Environment.GetEnvironmentVariable("CEL_HUDBUF")!="1"){
      OnGame(()=>{ var b=Celeste.Celeste.HudTarget; Celeste.Celeste.HudTarget=null; if(b!=null) b.Dispose(); }); Log("overlay buffer removed"); }
    for(int i=0;i<4;i++){ var c=Microsoft.Xna.Framework.Input.GamePad.GetCapabilities((Microsoft.Xna.Framework.PlayerIndex)i);
      if(c.IsConnected) Log("gamepad "+(i+1)+": "+Microsoft.Xna.Framework.Input.GamePad.GetGUIDEXT((Microsoft.Xna.Framework.PlayerIndex)i)); }
  }catch(Exception e){ Log(e.ToString()); } }
  static void Main(string[] args){ var t=new Thread(Start); t.IsBackground=true; t.Start(); } }
