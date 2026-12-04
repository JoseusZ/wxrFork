using System;
using System.Collections.Generic;
using System.Text;

namespace WxrInstaller
{
    /// <summary>
    /// The one parser for the machine-readable output of the WXR command line tools.
    ///
    /// WHY THIS CLASS EXISTS
    /// wxrsetup.exe, wxrpkg.exe and wxr.exe all answer with the same format when they are
    /// called with --lines:
    ///
    ///     &lt;KIND&gt;\t&lt;text&gt;              KIND is INFO, WARN, ERROR, OK, FAIL or NOTE
    ///     PROGRESS\t&lt;percent&gt;\t&lt;what&gt;  a percentage and what it is about
    ///     DATA\t&lt;key&gt;\t&lt;value&gt;          a fact for the caller
    ///
    /// The GUI installer reads that format from every tool, so the parsing lives here once
    /// and every tool shares it.  There is no second copy of the rules anywhere else.
    /// </summary>
    public static class LineTool
    {
        /// <summary>The kinds that mean "something went wrong".</summary>
        public static bool IsProblem(string kind) { return kind == "FAIL" || kind == "ERROR"; }

        /// <summary>
        /// Parses one raw line.  A line that is not in the format at all (a stray message, a
        /// line of a program that does not know about --lines) is reported as INFO with the
        /// whole line as its text, so nothing is ever lost.
        /// </summary>
        public static SetupLine Parse(string raw)
        {
            SetupLine l = new SetupLine();
            if (raw == null) { l.Kind = "INFO"; l.Text = ""; return l; }
            string[] f = raw.Split(new char[] { '\t' }, 3);
            l.Kind = f[0];
            if ((l.Kind == "DATA" || l.Kind == "PROGRESS") && f.Length == 3) { l.Key = f[1]; l.Text = f[2]; }
            else if (f.Length >= 2) l.Text = raw.Substring(f[0].Length + 1);
            else { l.Kind = "INFO"; l.Text = raw; }
            return l;
        }

        /// <summary>Windows command-line quoting (the rules of CommandLineToArgvW).</summary>
        public static string JoinArgs(IEnumerable<string> args)
        {
            StringBuilder b = new StringBuilder();
            foreach (string a in args)
            {
                if (b.Length > 0) b.Append(' ');
                if (a.Length > 0 && a.IndexOfAny(new char[] { ' ', '\t', '"' }) < 0) { b.Append(a); continue; }
                b.Append('"');
                int slashes = 0;
                foreach (char c in a)
                {
                    if (c == '\\') { slashes++; continue; }
                    if (c == '"') { b.Append('\\', slashes * 2 + 1); b.Append('"'); slashes = 0; continue; }
                    b.Append('\\', slashes); slashes = 0; b.Append(c);
                }
                b.Append('\\', slashes * 2);
                b.Append('"');
            }
            return b.ToString();
        }
    }
}
