declare module "*.mjs" {
  type EmscriptenModule = {
    FS: {
      writeFile(path: string, data: Uint8Array): void;
    };
    callMain(args: string[]): void;
  };

  type ModuleOptions = {
    canvas?: HTMLCanvasElement;
    locateFile?: (path: string) => string;
    noInitialRun?: boolean;
  };

  const createModule: (options?: ModuleOptions) => Promise<EmscriptenModule>;

  export default createModule;
}
