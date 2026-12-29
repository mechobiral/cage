# cage

A minimal, zero-dependency Linux sandbox that runs a command in isolated user, PID, IPC, UTS, and network namespaces.

## Build

```sh
make
```

## Usage

```sh
./cage <command> [arguments...]
```

For example:

```sh
./cage sh
```

The sandbox exits with the command's exit status and forwards `SIGINT` and `SIGTERM`.

## License

MIT
