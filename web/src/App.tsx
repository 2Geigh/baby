import "./App.css";
import createModule from "./lib/main.mjs";
import { useEffect, useRef, useState, type JSX } from "react";

const programs = [
  { label: "CHIP-8 Logo", rom: "/roms/chip8-test-suite/1-chip8-logo.ch8" },
];

function App() {
  const [programsList, setProgramsList] = useState<string[]>([]);
  const [gamesList, setGamesList] = useState<string[]>([]);
  const [testsList, setTestsList] = useState<string[]>([]);

  const [selectedProgramsType, setSelectedProgramsType] = useState<
    "tests" | "games"
  >("games");

  const canvasRef = useRef<HTMLCanvasElement>(null);
  const moduleRef = useRef<Awaited<ReturnType<typeof createModule>> | null>(
    null,
  );
  const [selectedRom, setSelectedRom] = useState(programs[0].rom);

  useEffect(() => {
    setGamesList(["Game 1", "Game 2", "Game 3", "Game 4", "Game 5"]);
    setTestsList(["Test 1", "Test 2", "Test 3", "Test 4", "Test 5"]);
  }, []);

  useEffect(() => {
    let cancelled = false;

    async function initialize() {
      if (!canvasRef.current) return;

      const module = await createModule({
        canvas: canvasRef.current,
        locateFile: (path: string) => `/lib/${path}`,
        noInitialRun: true,
      });

      if (cancelled) return;
      moduleRef.current = module;

      const response = await fetch(programs[0].rom);
      if (!response.ok) {
        throw new Error(`Could not load ROM: ${programs[0].rom}`);
      }

      const rom = new Uint8Array(await response.arrayBuffer());
      module.FS.writeFile("/program.ch8", rom);
      module.callMain(["/program.ch8"]);
    }

    initialize().catch(console.error);

    return () => {
      cancelled = true;
      moduleRef.current = null;
    };
  }, []);

  useEffect(() => {
    if (selectedProgramsType === "tests") {
      setProgramsList(testsList);
    } else {
      setProgramsList(gamesList);
    }
  }, [selectedProgramsType, testsList, gamesList]);

  const ProgramsListOptions: JSX.Element[] = programsList.map((program) => (
    <option key={program} value={program}>
      {program}
    </option>
  ));

  async function loadProgram(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();

    const module = moduleRef.current;
    if (!module) {
      console.error("The emulator is still initializing.");
      return;
    }

    try {
      const response = await fetch(selectedRom);
      if (!response.ok) throw new Error(`Could not load ROM: ${selectedRom}`);

      const rom = new Uint8Array(await response.arrayBuffer());
      module.FS.writeFile("/program.ch8", rom);
      module.callMain(["/program.ch8"]);
    } catch (error) {
      console.error(error);
    }
  }

  return (
    <main>
      <h1>
        <a
          target="_blank"
          href="https://upload.wikimedia.org/wikipedia/commons/0/0c/Tortoiseshell_cat_photo.jpg"
        >
          Baby!
        </a>{" "}
        CHIP-8 Emulator
      </h1>
      <section id="emulationWindow" className="flex flex-row bg-amber-500">
        <form
          className="flex flex-col bg-amber-600"
          onChange={(e) => {
            setSelectedProgramsType(
              (new FormData(e.currentTarget).get("programsType") as
                "tests" | "games") ?? "games",
            );
          }}
          onSubmit={loadProgram}
        >
          <h2>Select a program</h2>

          <div className="flex flex-row">
            <div>
              <input
                type="radio"
                id="games"
                value="games"
                name="programsType"
                defaultChecked
              />
              <label htmlFor="games">Games</label>
            </div>
            <div>
              <input
                type="radio"
                id="tests"
                value="tests"
                name="programsType"
              />
              <label htmlFor="tests">Tests</label>
            </div>
          </div>

          <select
            name="program"
            id="program"
            value={selectedRom}
            onChange={(e) => setSelectedRom(e.target.value)}
          >
            {ProgramsListOptions}
          </select>

          <input type="submit" value="Load Program" />
        </form>
      </section>

      <section id="emulatorDisplay" className="flex w-3xl h-2xl bg-black">
        <canvas id="canvas" ref={canvasRef}></canvas>
      </section>
    </main>
  );
}

export default App;
