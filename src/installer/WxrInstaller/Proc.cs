using System;
using System.Diagnostics;
using System.IO;
using System.Text;

namespace WxrInstaller
{
    /// <summary>
    /// Starting the command line tools in a way that works on Windows 7.
    ///
    /// WHY THIS CLASS EXISTS
    /// The installer is built for .NET 3.5, because that is what Windows 7 SP1 brings with
    /// it: a machine with nothing else installed has to be able to run it.
    ///
    /// ProcessStartInfo.StandardOutputEncoding was added in .NET 4.5, so on a real .NET 3.5
    /// it does not exist.  Asking for it would throw a MissingMethodException and the
    /// installer would not even start.  This class asks for the encoding only when the
    /// running framework has it, and falls back to the console code page (which is what
    /// the tools use when they are not redirected) when it does not.
    ///
    /// The tools write UTF-8 when they are asked to, and they are always asked to, so on
    /// .NET 3.5 the default decoding (the console code page) is right for the ASCII part
    /// of the output, and the non-ASCII part of a name is the only thing at risk.
    /// </summary>
    public static class Proc
    {
        /// <summary>True when the running framework knows StandardOutputEncoding.</summary>
        static readonly bool HasEncoding =
            typeof(ProcessStartInfo).GetProperty("StandardOutputEncoding") != null;

        /// <summary>
        /// Makes a ProcessStartInfo that runs the given program with the given arguments,
        /// with its output captured.
        /// </summary>
        public static ProcessStartInfo StartInfo(string exe, string args, string workDir)
        {
            ProcessStartInfo si = new ProcessStartInfo(exe, args);
            si.UseShellExecute = false;
            si.CreateNoWindow = true;
            si.RedirectStandardOutput = true;
            si.RedirectStandardError = true;
            if (HasEncoding)
            {
                si.StandardOutputEncoding = Encoding.UTF8;
                si.StandardErrorEncoding = Encoding.UTF8;
            }
            if (!string.IsNullOrEmpty(workDir) && Directory.Exists(workDir)) si.WorkingDirectory = workDir;
            return si;
        }
    }
}
