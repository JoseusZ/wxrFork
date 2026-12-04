using System;
using System.Globalization;
using System.Threading;
using System.Windows.Forms;

namespace WxrInstaller
{
    /// <summary>
    /// The language of the window.
    ///
    /// WHY IT IS DONE THIS WAY
    /// The installer and the app manager speak the language of Windows.  Windows 7 has one
    /// interface language per installation, so GetUserDefaultUILanguage() is the right
    /// question to ask; the user can still change it with the usual Windows tools.
    ///
    /// There is ONE table of strings for both languages, so a text can never exist in one
    /// language and be missing in the other.  Every entry has the English text first and the
    /// Spanish text second; the index of the language chooses between them.
    /// </summary>
    public static class Loc
    {
        /// <summary>0 = English, 1 = Spanish.</summary>
        public static int Lang { get; private set; }

        /// <summary>True when the user has chosen the language and Detect must not change it.</summary>
        static bool forced;

        /// <summary>True when the window is in Spanish.</summary>
        public static bool Spanish { get { return Lang == 1; } }

        /// <summary>
        /// The language of Windows: Spanish for the Spanish language ids, English for
        /// everything else.  A German or French Windows gets the English texts, which is
        /// what a program with no translation for those languages has to show.
        /// </summary>
        public static void Detect()
        {
            if (forced) return;   // the user chose the language: it does not change
            Lang = 0;
            try
            {
                // The primary language id of a Win32 language id is the low 10 bits.
                // Spanish is 0x0A (es = 0x000A, es-ES = 0x0C0A, es-MX = 0x080A,
                // es-419 = 0x580A, ...).  0x0C is FRENCH, not Spanish.
                int l = CultureInfo.CurrentUICulture.LCID;
                if ((l & 0x3FF) == 0x0A) { Lang = 1; return; }
            }
            catch (Exception) { }
            // The culture of .NET is not always the language of the shell (it can be the
            // language of the user's formatting preferences), so the shell is asked too.
            try
            {
                int l = GetUserDefaultUILanguage();
                if ((l & 0x3FF) == 0x0A) Lang = 1;
            }
            catch (Exception) { }
        }

        [System.Runtime.InteropServices.DllImport("kernel32.dll")]
        static extern ushort GetUserDefaultUILanguage();

        /// <summary>
        /// Forces a language.  It wins over Detect(), so a window that calls Detect() when it
        /// is built cannot undo the choice.  Used by the /lang switch and by the tests.
        /// </summary>
        public static void Force(int lang) { Lang = lang == 1 ? 1 : 0; forced = true; }

        /// <summary>
        /// The text of an entry: the Spanish one when Windows is in Spanish, the English one
        /// otherwise.  The table is a flat array of pairs (English, Spanish).
        /// </summary>
        static readonly string[] T = {
            // 0
            "WXR Setup", "Instalador de WXR",
            // 2
            "WXR Apps", "Aplicaciones de WXR",
            // 4
            "Apps", "Aplicaciones",
            // 6
            "Store", "Tienda",
            // 8
            "Install", "Instalar",
            // 10
            "Shortcuts", "Accesos directos",
            // 12
            "Run", "Ejecutar",
            // 14
            "Diagnostics", "Diagnóstico",
            // 16
            "Uninstall", "Desinstalar",
            // 18
            "Name", "Nombre",
            // 20
            "Publisher", "Editor",
            // 22
            "Version", "Versión",
            // 24
            "Architecture", "Arquitectura",
            // 26
            "Status", "Estado",
            // 28
            "Installed", "Instalada",
            // 30
            "Not installed", "No instalada",
            // 32
            "Refresh", "Actualizar",
            // 34
            "Download", "Descargar",
            // 36
            "Product ID or package family name", "Id. de producto o nombre de familia del paquete",
            // 38
            "Open a .msix or .appxbundle", "Abrir un .msix o .appxbundle",
            // 40
            "Create the Start menu entries", "Crear los accesos directos del menú de inicio",
            // 42
            "Pin the manager to the taskbar", "Anclar el gestor a la barra de tareas",
            // 44
            "Launch the app", "Lanzar la aplicación",
            // 46
            "Why did an app fail?", "¿Por qué falló una aplicación?",
            // 48
            "No failures were recorded.", "No se ha registrado ningún fallo.",
            // 50
            "Working...", "Trabajando...",
            // 52
            "Cancel", "Cancelar",
            // 54
            "Close", "Cerrar",
            // 56
            "Details", "Detalles",
            // 58
            "Show technical details", "Ver detalles técnicos",
            // 60
            "Select a package to install", "Selecciona un paquete para instalar",
            // 62
            "Select an app to uninstall", "Selecciona una aplicación para desinstalar",
            // 64
            "Select an app to launch", "Selecciona una aplicación para lanzar",
            // 66
            "The command failed.", "La orden ha fallado.",
            // 68
            "Nothing to do.", "No hay nada que hacer.",
            // 70
            "The app manager could not be started.", "No se ha podido iniciar el gestor de aplicaciones.",
            // 72
            "WXR is not installed", "WXR no está instalado",
            // 74
            "Open the app manager", "Abrir el gestor de aplicaciones",
            // 76
            "Refresh the Start menu entries", "Actualizar los accesos directos del menú de inicio",
            // 78
            "Applications found", "Aplicaciones encontradas",
            // 80
            "This app is not installed. Download it with the Store tab, then launch it from here.",
            "Esta aplicación no está instalada. Descárgala en la pestaña Tienda y luego lánzala desde aquí.",
            // 82
            "The app started.", "La aplicación se ha iniciado.",
            // 84
            "The app could not be started.", "No se ha podido iniciar la aplicación.",
            // 86
            "The package was installed.", "El paquete se ha instalado.",
            // 88
            "The package was removed.", "El paquete se ha desinstalado.",
            // 90
            "The app was downloaded and installed.", "La aplicación se ha descargado e instalado.",
            // 92
            "The Start menu entries are up to date.", "Los accesos directos del menú de inicio están al día.",
            // 94
            "WXR could not be found. Install it first.", "No se ha encontrado WXR. Instálalo primero.",
            // 96
            "Launch", "Lanzar",
            // 98
            "Add to Start menu", "Añadir al menú de inicio",
            // 100
            "Add to taskbar", "Añadir a la barra de tareas",
            // 102
            "The launcher is ready. You can open the app manager at any time.",
            "El lanzador está listo. Puedes abrir el gestor de aplicaciones en cualquier momento.",
            // 104
            "The shortcuts were created.", "Se han creado los accesos directos.",
            // 106
            "Open the app manager now?", "¿Abrir ahora el gestor de aplicaciones?",
            // 108
            "Reading the installed packages...", "Leyendo los paquetes instalados...",
            // 110
            "Frameworks and resource packs are not shown.", "No se muestran los marcos ni los paquetes de recursos.",
            // 112
            "Failed to start", "No se ha podido iniciar",
            // 114
            "requires components", "necesita componentes",
            // 116
            "The app failed to start. The Diagnostics tab says why.", "La aplicación no se ha podido iniciar. La pestaña Diagnóstico dice por qué.",
            // 118
            "Ready", "Listo",
            // 120
            "Filter", "Filtrar",
            // 122
            "All", "Todas",
            // 124
            "Language", "Idioma",
            // 126
            "English", "Inglés",
            // 128
            "Spanish", "Español",
            // 130
            "The app manager is not installed. Run the setup program again and choose the launcher.",
            "El gestor de aplicaciones no está instalado. Ejecuta otra vez el instalador y elige el lanzador.",
            // 132
            "Open", "Abrir",
            // 134
            "Add", "Añadir",
            // 136
            "Install the app manager with the launcher", "Instalar el gestor de aplicaciones con el lanzador",
            // 138
            "This adds the app manager (a window that lists, installs, starts and removes the apps).",
            "Esto añade el gestor de aplicaciones (una ventana que lista, instala, lanza y quita las aplicaciones).",
            // 140
            "This will be installed with the launcher:", "Esto se instalará con el lanzador:",
            // 142
            "Start menu entry", "Acceso directo en el menú de inicio",
            // 144
            "Taskbar shortcut", "Acceso directo en la barra de tareas",
            // 146
            "Open the app manager", "Abrir el gestor de aplicaciones",
            // 148
            "The installation is complete.", "La instalación ha terminado.",
            // 150
            "Search the Store", "Buscar en la tienda",
            // 152
            "cannot start {0}: {1}", "no se puede iniciar {0}: {1}",
            // 154
            "Shortcut options", "Opciones de acceso directo",
            // 156
            "Accept", "Aceptar",
            // 157
            "the shortcut could not be created", "no se ha podido crear el acceso directo",
            // 158
            "The WXR environment could not be found.", "No se ha encontrado el entorno de WXR.",
            // 159
            "Install WXR first and try again.", "Instala WXR primero y vuelve a intentarlo.",
        };

        /// <summary>The text of an entry, in the language of Windows.</summary>
        public static string S(int id)
        {
            // the table is a flat array of pairs: the English text is at the even index and
            // the Spanish one right after it.
            int i = id + (Spanish ? 1 : 0);
            if (i < 0 || i >= T.Length) return "";
            return T[i];
        }

        /// <summary>The text of an entry with a {0} in it.</summary>
        public static string S(int id, object a0) { return string.Format(S(id), a0); }
        /// <summary>The text of an entry with two {0} and {1} in it.</summary>
        public static string S(int id, object a0, object a1) { return string.Format(S(id), a0, a1); }
    }
}
