// Desktop shell. The window is Neutralino. The Go process serves this page
// and the /api and /events endpoints. Wails is not part of the IDE.

type Listener = (data: any) => void

const listeners = new Map<string, Set<Listener>>()
const eventNames = ['run:start', 'run:stdout', 'run:stderr', 'run:exit', 'run:stopped', 'lsp:message', 'editor:start', 'editor:event', 'editor:log', 'editor:exit']
let source: EventSource | null = null

function ensureEvents() {
  if (source || typeof EventSource === 'undefined') return
  source = new EventSource('/events')
  for (const name of eventNames) {
    source.addEventListener(name, (ev) => {
      const raw = (ev as MessageEvent).data as string
      let data: any = raw
      try {
        data = JSON.parse(raw)
      } catch {
        data = raw
      }
      listeners.get(name)?.forEach((fn) => fn(data))
    })
  }
}

async function call(method: string, body?: object) {
  const res = await fetch('/api/' + method, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(body ?? {}),
  })
  const data = await res.json()
  if (!data.ok) {
    throw new Error(data.error || method + ' failed')
  }
  return data.result
}

// Off Windows the IDE window keeps the OS frame (moving and resizing come from
// it), so the title bar buttons go straight to Neutralino.
function nativeFrame(): boolean {
  const os = (window as any).NL_OS
  return !!os && os !== 'Windows' && !!(window as any).Neutralino?.window
}

// Off Windows the file dialogs are Neutralino's (GTK / Cocoa); Go has Win32 ones only.
const neuOS = () => (window as any).Neutralino.os
const mbFilters = [
  { name: 'moonBASIC', extensions: ['mb'] },
  { name: 'All files', extensions: ['*'] },
]

function installBackend() {
  window.runtime = {
    EventsOn(eventName, callback) {
      ensureEvents()
      if (!listeners.has(eventName)) listeners.set(eventName, new Set())
      listeners.get(eventName)!.add(callback)
      return () => listeners.get(eventName)?.delete(callback)
    },
    WindowMinimise() {
      if (nativeFrame()) void (window as any).Neutralino.window.minimize()
      else void call('WindowMinimise')
    },
    WindowToggleMaximise() {
      if (nativeFrame()) {
        const w = (window as any).Neutralino.window
        void w.isMaximized().then((m: boolean) => (m ? w.unmaximize() : w.maximize()))
      } else void call('WindowToggleMaximise')
    },
    WindowStartResize(edge: string) {
      void call('WindowStartResize', { edge })
    },
    WindowStartMove() {
      void call('WindowStartMove')
    },
    Quit() {
      void call('Quit')
    },
  }
  window.go = {
    main: {
      App: {
        OpenFile: (path: string) => call('OpenFile', { path }),
        SaveFile: (path: string, content: string) => call('SaveFile', { path, content }),
        SelectOpenFile: async () => {
          if (!nativeFrame()) return call('SelectOpenFile')
          const [path] = await neuOS().showOpenDialog('Open', { filters: mbFilters })
          return path ? call('OpenFile', { path }) : { path: '', name: '', content: '', isBinary: false }
        },
        SelectSaveFile: async (defaultName: string, content: string) => {
          if (!nativeFrame()) return call('SelectSaveFile', { defaultName, content })
          const path = await neuOS().showSaveDialog('Save As', { defaultPath: defaultName, filters: mbFilters })
          return path ? call('SelectSaveFile', { defaultName, content, path }) : ''
        },
        SelectProjectDirectory: async () => {
          if (!nativeFrame()) return call('SelectProjectDirectory')
          return (await neuOS().showFolderDialog('Open Project')) || ''
        },
        GetProjectTree: (rootPath: string) => call('GetProjectTree', { rootPath }),
        SetBreakpoints: (lines: string) => call('SetBreakpoints', { lines }),
        DebugCommand: (line: string) => call('DebugCommand', { line }),
        RunProgram: (code: string, filePath: string, debug: boolean) => call('RunProgram', { code, filePath, debug }),
        StopProgram: () => call('StopProgram'),
        BuildExecutable: (filePath: string, outputDir: string, targetOS: string) => call('BuildExecutable', { filePath, outputDir, targetOS }),
        GetSettings: () => call('GetSettings'),
        SaveSettings: (settings: any) => call('SaveSettings', { settings }),
        GetRepoRoot: () => call('GetRepoRoot'),
        SendLSP: (body: string) => call('SendLSP', { body }),
        IsLspRunning: () => call('IsLspRunning'),
        LoadProject: (path: string) => call('LoadProject', { path }),
        SaveProject: (root: string, project: any) => call('SaveProject', { root, project }),
        InitProject: (root: string) => call('InitProject', { root }),
        CreateProject: (parent: string, name: string, template: string) => call('CreateProject', { parent, name, template }),
        ListProjectTemplates: () => call('ListProjectTemplates'),
        DefaultProjectsDir: () => call('DefaultProjectsDir'),
        GetRecentProjects: () => call('GetRecentProjects'),
        RemoveRecentProject: (path: string) => call('RemoveRecentProject', { path }),
        CreateScene: (path: string) => call('CreateScene', { path }),
        OpenSceneEditor: (file: string, root: string) => call('OpenSceneEditor', { file, root }),
      },
    },
  }
}

installBackend()

const neu = (window as any).Neutralino
if (neu?.init) {
  neu.init()
}
