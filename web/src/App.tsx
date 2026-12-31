import "./App.css";
import { useEffect, useState, type JSX } from "react";
import instantiateEmulator from "../public/lib/baby.js";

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

  const [selectedRom, setSelectedRom] = useState(programs[0].rom);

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

  const ProgramsListOptions: JSX.Element[] = programsList.map((program) => (
    <option key={program} value={program}>
      {program}
    </option>
  ));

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
          // onSubmit={loadProgram}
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
        <canvas
          id="canvas"
          onContextMenu={(e) => {
            e.preventDefault();
          }}
        ></canvas>
      </section>
    </main>
  );
}

export default App;
