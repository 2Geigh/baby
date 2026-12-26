import {
  useEffect,
  useRef,
  useState,
  type Dispatch,
  type FC,
  type JSX,
  type SetStateAction,
} from "react";
import "./App.css";

type ProgramType = "games" | "tests";

type ControlPanelProps = {
  setSelectedProgramsType: Dispatch<SetStateAction<ProgramType>>;
  programsList: string[];
};

const ControlPanel: FC<ControlPanelProps> = ({
  setSelectedProgramsType,
  programsList,
}) => {
  const ProgramsListOptions: JSX.Element[] = programsList.map((program) => (
    <option key={program} value={program}>
      {program}
    </option>
  ));

  return (
    <section id="emulationWindow" className="flex flex-row bg-amber-500">
      <form
        className="flex flex-col bg-amber-600"
        onChange={(e) => {
          setSelectedProgramsType(e.currentTarget.programsType.value);
        }}
        onSubmit={(e) => {
          e.preventDefault();
        }}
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
            <input type="radio" id="tests" value="tests" name="programsType" />
            <label htmlFor="tests">Tests</label>
          </div>
        </div>

        <select name="program" id="program">
          {ProgramsListOptions}
        </select>

        <input type="submit" value="Load Program" />
      </form>
    </section>
  );
};

const WasmDisplay: FC = () => {
  const canvasRef = useRef<HTMLCanvasElement>(null);

  useEffect(() => {
    let cancelled = false;

    async function start() {
      const { default: createModule } = await import("./lib/main.mjs");
      if (cancelled || !canvasRef.current) return;

      const response = await fetch("/roms/1-chip8-logo.ch8");
      if (!response.ok) throw new Error("Could not load ROM");
      const rom = new Uint8Array(await response.arrayBuffer());

      const module = await createModule({
        canvas: canvasRef.current,
        locateFile: (path: string) => `/lib/${path}`,
        noInitialRun: true,
      });

      module.FS.writeFile("/program.ch8", rom);
      module.callMain(["/program.ch8"]);
    }

    start().catch(console.error);
    return () => {
      cancelled = true;
    };
  }, []);

  return <canvas ref={canvasRef} />;
};

const Console: FC = () => {
  const [programsList, setProgramsList] = useState<string[]>([]);
  const [gamesList, setGamesList] = useState<string[]>([]);
  const [testsList, setTestsList] = useState<string[]>([]);

  const [selectedProgramsType, setSelectedProgramsType] =
    useState<ProgramType>("games");

  useEffect(() => {
    setGamesList(["Game 1", "Game 2", "Game 3", "Game 4", "Game 5"]);
    setTestsList(["Test 1", "Test 2", "Test 3", "Test 4", "Test 5"]);
  }, []);

  useEffect(() => {
    if (selectedProgramsType === "tests") {
      setProgramsList(testsList);
    } else {
      setProgramsList(gamesList);
    }
  }, [selectedProgramsType, testsList, gamesList]);

  return (
    <>
      <h1>
        <a
          target="_blank"
          rel="noreferrer"
          href="https://upload.wikimedia.org/wikipedia/commons/0/0c/Tortoiseshell_cat_photo.jpg"
        >
          Baby!
        </a>{" "}
        CHIP-8 Emulator
      </h1>

      <ControlPanel
        setSelectedProgramsType={setSelectedProgramsType}
        programsList={programsList}
      />
      <WasmDisplay />
    </>
  );
};

function App() {
  return (
    <main>
      <Console />
    </main>
  );
}

export default App;
