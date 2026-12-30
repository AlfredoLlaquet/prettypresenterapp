[Setup]
AppId=org.thecrumbs.PrettyPresenter
AppName=Pretty Presenter™
AppVersion={#AppVersion}
AppPublisher=Alfredo Llaquet-Alsina
AppPublisherURL=https://github.com/AlfredoLlaquet/prettypresenterapp
AppSupportURL=https://github.com/AlfredoLlaquet/prettypresenterapp/issues
AppUpdatesURL=https://github.com/AlfredoLlaquet/prettypresenterapp/releases
DefaultDirName={localappdata}\Programs\Pretty Presenter
DefaultGroupName=Pretty Presenter™
DisableProgramGroupPage=yes
UsePreviousGroup=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.18362
CloseApplications=yes
RestartApplications=no
WizardStyle=modern
DisableWelcomePage=no
UninstallDisplayIcon={app}\prettypresenter.exe
SetupIconFile={#PayloadDir}\presenter.ico
OutputDir={#OutputFolder}
OutputBaseFilename={#InstallerName}
Compression=lzma2
SolidCompression=yes
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Pretty Presenter™ Setup

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked

[Files]
Source: "{#PayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[InstallDelete]
Type: files; Name: "{userprograms}\Pretty Presenter\Pretty Presenter.lnk"
Type: files; Name: "{userdesktop}\Pretty Presenter.lnk"; Tasks: desktopicon
Type: dirifempty; Name: "{userprograms}\Pretty Presenter"

[Icons]
Name: "{group}\Pretty Presenter™"; Filename: "{app}\prettypresenter.exe"
Name: "{userdesktop}\Pretty Presenter™"; Filename: "{app}\prettypresenter.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\prettypresenter.exe"; Description: "Launch &Pretty Presenter™"; Flags: nowait postinstall skipifsilent
