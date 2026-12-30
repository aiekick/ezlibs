# ezProcess

A program started with its input and its output in our hands, talked to line by line, in one header :
`include/ezlibs/ezProcess.hpp`, class `ez::Process`, C++11.

- `Process(largestLine)` : a line longer than that (1 MiB by default) is a mistake, taken as the end of the program.
- `start(command, reason)` : the program, looked for in the `PATH` if it has no folder, then what it is given, with no
  shell in between. False : `reason` says why. The errors of the program go where ours go.
- `getOutput()` : the file descriptor to wait on with `poll`, beside those of a window for instance.
- `readLines(lines)` : the whole lines said since the last time, without waiting. False : it will say nothing more.
- `writeLine(line)` : false when it does not listen any more. The app ignores `SIGPIPE`, else writing to a program that
  is over ends the app too. The program started gets it back.
- `stop()`, also at the destruction : its input ends, then it is waited for. For the programs that end with their input.
- `startAlone(command, reason)`, static : a program that goes on after us, away from our terminal, with nothing to read.
  Nobody has to wait for its end. False : `reason` says why it did not start.

On unix. On windows and on the web, `start` and `startAlone` fail and say it.

```cpp
#include <ezlibs/ezProcess.hpp>

std::signal(SIGPIPE, SIG_IGN);
ez::Process process;
std::string reason;
if (process.start({"cat"}, reason)) {
    process.writeLine("hello");
    pollfd end{process.getOutput(), POLLIN, 0};
    poll(&end, 1, 1000);
    std::vector<std::string> lines;
    process.readLines(lines);  // "hello"
}
```
