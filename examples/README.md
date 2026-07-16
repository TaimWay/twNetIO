# twNetIO Examples

This directory contains runnable example programs that demonstrate the twNetIO API.

## Building

Each example is a standalone `.c` file. Build from the project root:

```sh
make examples name=simple_get
```

Or manually with gcc:

```sh
gcc -std=c99 -I../include -o simple_get simple_get.c ../src/*.c -lcurl
```

## Examples

| File             | Description                                      |
|------------------|--------------------------------------------------|
| `simple_get.c`   | Minimal one-shot GET request                     |
| `session_post.c` | POST JSON with a configured session and headers  |
| `file_upload.c`  | Upload a file via HTTP PUT                       |
| `ssl_config.c`   | SSL certificate verification configuration       |

## Running

Most examples target `https://httpbin.org` which is a public HTTP testing service.
An active internet connection is required.
