using System;
using System.IO;
using System.Runtime.InteropServices;
using Tizen;
using Tizen.Applications;

namespace RetroArchTizen
{
    /// <summary>
    /// Starts RetroArch (lib/libretroarch.so) and forwards the app life cycle
    /// to it. RetroArch opens its own fullscreen Wayland window and handles
    /// all input, video and audio itself.
    /// </summary>
    internal sealed class App : CoreUIApplication
    {
        private const string Tag = "RetroArch";
        private const string Lib = "libretroarch.so";

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate void ExitCallback(int code);

        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
        private static extern int ra_tizen_start(string dataDir, string resDir,
            string libDir, string corePath, string contentPath, ExitCallback onExit);

        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
        private static extern void ra_tizen_pause();

        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
        private static extern void ra_tizen_resume();

        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
        private static extern void ra_tizen_quit();

        [DllImport("libdl.so.2")]
        private static extern IntPtr dlopen(string file, int mode);

        [DllImport("libdl.so.2")]
        private static extern IntPtr dlerror();

        private const int RTLD_NOW = 2;

        // Kept in a field so the GC never collects the delegate native code holds.
        private ExitCallback _onExit;
        private bool _started;

        protected override void OnCreate()
        {
            base.OnCreate();

            string res = DirectoryInfo.Resource;
            string root = Directory.GetParent(res.TrimEnd('/')).FullName;
            string lib = Path.Combine(root, "lib");
            string data = DirectoryInfo.Data;

            // Load our library by its full path first; the DllImports above then
            // bind to the already loaded copy whatever the runtime's search path is.
            string libPath = Path.Combine(lib, Lib);
            if (dlopen(libPath, RTLD_NOW) == IntPtr.Zero)
            {
                Log.Error(Tag, "dlopen " + libPath + ": " + Marshal.PtrToStringAnsi(dlerror()));
                Exit();
                return;
            }

            _onExit = code =>
            {
                Log.Info(Tag, "RetroArch exited (" + code + ")");
                Exit();
            };

            int ret = ra_tizen_start(data, res, lib, null, null, _onExit);
            if (ret != 0)
            {
                Log.Error(Tag, "ra_tizen_start failed: " + ret);
                Exit();
                return;
            }
            _started = true;
        }

        protected override void OnPause()
        {
            base.OnPause();
            if (_started)
                ra_tizen_pause();
        }

        protected override void OnResume()
        {
            base.OnResume();
            if (_started)
                ra_tizen_resume();
        }

        protected override void OnTerminate()
        {
            if (_started)
            {
                _started = false;
                ra_tizen_quit();
            }
            base.OnTerminate();
        }

        private static void Main(string[] args)
        {
            var app = new App();
            app.Run(args);
        }
    }
}
