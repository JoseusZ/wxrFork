using System;
using System.Collections.Generic;
using System.Windows.Forms;

namespace WxrInstaller
{
    /// <summary>
    /// The language of the setup wizard.
    ///
    /// WHY THIS IS DONE THIS WAY
    /// The wizard was written in English and its text lives in Main.Designer.cs.  That file
    /// must not be touched: it is the original program and it has to keep working exactly
    /// as it was written.  So the Spanish text is applied AFTER the window is built: this
    /// file knows the English text of every control of the wizard and what it says in
    /// Spanish, and it watches the controls to translate whatever they are told to show.
    ///
    /// HOW THE WATCH WORKS
    /// Every control of the wizard gets a TextChanged handler.  When the wizard writes a
    /// new text into a control, the handler looks that text up in the table and writes the
    /// Spanish one instead.  This is what makes the translation work for the texts the
    /// wizard builds at run time ("Installed in C:\WXR", "Select an ISO and a location",
    /// the step names that come from wxrsetup) as well as for the fixed ones.
    ///
    /// The handler re-entrancy is not a problem: writing the Spanish text raises
    /// TextChanged again, and the second time the text is not in the table, so it stops.
    ///
    /// Nothing here can break the installer: every step is inside a try, and a control
    /// whose text is not in the table keeps the English one.
    /// </summary>
    public static class MainLoc
    {
        /// <summary>The title of the window.</summary>
        const string WindowTitle = "Instalador de WXR";

        /// <summary>
        /// The English text of the wizard and its Spanish version.  The key is the name the
        /// designer gave to the control, because that is what is known before the wizard
        /// starts working.
        ///
        /// A command link has two lines, so its entry holds both: the first is the main
        /// line and the second the smaller note under it.
        /// </summary>
        static readonly Dictionary<string, string[]> ByName = new Dictionary<string, string[]>(StringComparer.Ordinal)
        {
            { "titleLabel1", new string[] { "Instalador de WXR" } },
            { "pageStart", new string[] { "Inicio" } },
            { "linkExpress", new string[] { "Instalación rápida (recomendada)", "Instala en C:\\WXR con los componentes estándar." } },
            { "linkCustom", new string[] { "Instalación personalizada", "Elige la carpeta de instalación y los componentes." } },
            { "labelCheckNote", new string[] { "(aquí aparecen los avisos del análisis del sistema)" } },

            { "pagePaths", new string[] { "Selección" } },
            { "titleLabel2", new string[] { "Selecciona una ISO" } },
            { "labelIso", new string[] { "Archivo ISO de Windows 10:" } },
            { "buttonIsoBrowse", new string[] { "Examinar..." } },
            { "labelFolder", new string[] { "Instalar en:" } },
            { "buttonFolderBrowse", new string[] { "Examinar..." } },
            { "labelIsoWhy", new string[] { "¿Por qué una ISO? WXR hace funcionar las aplicaciones sobre los archivos del propio Windows 10 de Microsoft (XAML, multimedia, gráficos y más). No se pueden distribuir con WXR, así que la instalación copia los que hacen falta (unos 450 MB) desde tu ISO de Windows 10. La ISO solo se lee: puedes conservarla o borrarla después. No hace falta clave de producto ni activación. Usa Windows 10 versión 22H2 de 64 bits." } },
            { "linkGetIso", new string[] { "Descargar Windows 10 desde Microsoft" } },

            { "pageComponents", new string[] { "Componentes" } },
            { "titleLabel3", new string[] { "Selecciona los componentes" } },

            { "pageProcess", new string[] { "Proceso" } },
            { "titleLabel4", new string[] { "Instalando" } },

            { "pageBlocked", new string[] { "Bloqueado" } },
            { "titleLabel5", new string[] { "WXR todavía no se puede instalar" } },
            { "labelBlocked", new string[] { "(lo que falta y cómo solucionarlo)" } },

            { "pageDone", new string[] { "Terminado" } },
            { "titleLabel6", new string[] { "WXR está instalado" } },
            { "labelDone", new string[] { "WXR no incluye ninguna aplicación. Los enlaces de abajo explican cómo conseguirlas." } },
            { "linkFaq", new string[] { "Preguntas frecuentes" } },
            { "linkGetApps", new string[] { "Dónde conseguir aplicaciones" } },

            { "pageMaintain", new string[] { "Mantenimiento" } },
            { "titleLabel7", new string[] { "Cambiar WXR" } },
            { "labelMaintain", new string[] { "(carpeta de instalación)" } },
            { "linkRepair", new string[] { "Reparar o actualizar", "Vuelve a colocar los archivos propios de WXR y rehace sus ajustes de Windows. Las aplicaciones instaladas se conservan." } },
            { "linkUninstall", new string[] { "Desinstalar", "Elimina WXR, los archivos de Windows 10 y todas las aplicaciones instaladas en él." } },

            { "buttonBack", new string[] { "< Atrás" } },
            { "buttonNext", new string[] { "Siguiente >" } },
            { "buttonCancel", new string[] { "Cancelar" } },
        };

        /// <summary>
        /// The texts the wizard builds while it works, found by their English text.
        /// </summary>
        static readonly Dictionary<string, string> ByText = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            { "Checking this computer...", "Analizando este equipo..." },
            { "Select an ISO", "Selecciona una ISO" },
            { "Select an ISO and a location", "Selecciona una ISO y una ubicación" },
            { "Select components", "Selecciona los componentes" },
            { "Install", "Instalar" },
            { "Next >", "Siguiente >" },
            { "< Back", "< Atrás" },
            { "Cancel", "Cancelar" },
            { "Close", "Cerrar" },
            { "Fix the problem above, then run setup again.", "Soluciona el problema de arriba y vuelve a ejecutar la instalación." },
        };

        /// <summary>The prefixes: the English prefix and the Spanish one.</summary>
        static readonly string[][] Prefixes = new string[][]
        {
            new string[] { "Installed in ", "Instalado en " },
        };

        /// <summary>
        /// Applies the language to the wizard.  Does nothing when Windows is in English, so
        /// the original program is exactly the same as it was.
        /// </summary>
        public static void Apply(Form form)
        {
            try
            {
                if (!Loc.Spanish) return;
                form.Text = WindowTitle;
                Walk(form);
            }
            catch (Exception) { }   // a missing translation must never break the installer
        }

        /// <summary>
        /// Walks the controls of the window and translates each of them, then watches it
        /// for the texts the wizard writes later.
        /// </summary>
        static void Walk(Control c)
        {
            try
            {
                string[] es;
                if (ByName.TryGetValue(c.Name, out es)) SetText(c, es);
                c.TextChanged += delegate { OnTextChanged(c); };
            }
            catch (Exception) { }
            foreach (Control ch in c.Controls) Walk(ch);
        }

        /// <summary>
        /// The wizard wrote something new in a control.  If it is an English text the table
        /// knows, the Spanish one is written instead.
        /// </summary>
        static void OnTextChanged(Control c)
        {
            try
            {
                string t = c.Text;
                if (string.IsNullOrEmpty(t)) return;
                // the text of a command link has two lines: the text and the note
                if (c is Controls.CommandLink)
                {
                    Controls.CommandLink cl = (Controls.CommandLink)c;
                    string[] es;
                    if (ByName.TryGetValue(c.Name, out es))
                    {
                        if (cl.Text != es[0]) { cl.Text = es[0]; return; }
                        if (es.Length > 1 && cl.Note != es[1]) cl.Note = es[1];
                    }
                    return;
                }
                string tr = Translate(t);
                if (tr != null && tr != t) c.Text = tr;
            }
            catch (Exception) { }
        }

        /// <summary>
        /// The Spanish of an English text, or null when there is no translation.
        ///
        /// A text made of several lines is translated line by line, so the sentences the
        /// wizard appends at run time are translated too: the wizard writes
        /// "&lt;error&gt;\n\nFix the problem above, then run setup again." and the whole
        /// string is not in the table, but every line of it is.
        /// </summary>
        static string Translate(string t)
        {
            if (string.IsNullOrEmpty(t)) return null;
            string es;
            if (ByText.TryGetValue(t, out es)) return es;
            // a text that starts with a known prefix keeps the rest of it
            foreach (string[] p in Prefixes)
                if (t.StartsWith(p[0], StringComparison.Ordinal))
                    return p[1] + t.Substring(p[0].Length);

            // several lines: translate the ones that are known and keep the others
            if (t.IndexOf('\n') >= 0)
            {
                string[] lines = t.Split('\n');
                bool any = false;
                for (int i = 0; i < lines.Length; i++)
                {
                    string l = lines[i].TrimEnd('\r');
                    string s = TranslateOne(l);
                    if (s != null && s != l) { lines[i] = s; any = true; }
                }
                if (any) return string.Join("\n", lines);
            }
            return null;
        }

        /// <summary>The Spanish of a single line, or null when there is no translation.</summary>
        static string TranslateOne(string t)
        {
            string es;
            if (ByText.TryGetValue(t, out es)) return es;
            foreach (string[] p in Prefixes)
                if (t.StartsWith(p[0], StringComparison.Ordinal))
                    return p[1] + t.Substring(p[0].Length);
            return null;
        }

        /// <summary>Writes the Spanish text into a control, keeping the note of a command link.</summary>
        static void SetText(Control c, string[] es)
        {
            if (c is Controls.CommandLink)
            {
                Controls.CommandLink cl = (Controls.CommandLink)c;
                cl.Text = es[0];
                if (es.Length > 1) cl.Note = es[1];
                return;
            }
            if (c is LinkLabel) ((LinkLabel)c).Text = es[0];
            else if (c is Button) ((Button)c).Text = es[0];
            else if (c is Label) ((Label)c).Text = es[0];
            else if (c is TabPage) ((TabPage)c).Text = es[0];
            else if (c is CheckBox) ((CheckBox)c).Text = es[0];
            else if (c is RadioButton) ((RadioButton)c).Text = es[0];
        }
    }
}