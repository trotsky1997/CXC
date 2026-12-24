#!/usr/bin/env python3
"""Live Linux CUDA resident-session stream integration test."""

import argparse
import json
import os
from pathlib import Path
import selectors
import subprocess
import sys
import time


READ_TIMEOUT = 60.0
MAX_REPLY_BYTES = 32 * 1024 * 1024
MAX_SOURCE_BYTES = 7000


def require(condition, message):
    if not condition:
        raise AssertionError(message)


class LiveSession:
    def __init__(self, stage):
        self.process = subprocess.Popen(
            [str(stage), 'resident-session-stream', '--device', 'gpu'],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            bufsize=0,
        )
        self.pending = bytearray()
        self.selector = selectors.DefaultSelector()
        self.selector.register(self.process.stdout, selectors.EVENT_READ)

    def send(self, command):
        data = (command + '\n').encode('ascii')
        require(len(data) <= 16384, 'command exceeds stream line limit')
        view = memoryview(data)
        while view:
            count = self.process.stdin.write(view)
            require(count is not None and count > 0, 'stdin write failed')
            view = view[count:]
        self.process.stdin.flush()

    def reply(self):
        deadline = time.monotonic() + READ_TIMEOUT
        while b'\n' not in self.pending:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not self.selector.select(remaining):
                raise TimeoutError('resident-session reply timed out')
            chunk = os.read(self.process.stdout.fileno(), 65536)
            require(bool(chunk), 'resident-session ended before replying')
            self.pending.extend(chunk)
            require(len(self.pending) <= MAX_REPLY_BYTES, 'reply exceeds size limit')
        line, _, rest = self.pending.partition(b'\n')
        self.pending = bytearray(rest)
        return json.loads(line)

    def operation(self, command, retained):
        self.send(command)
        reply = self.reply()
        op = command.split()[0]
        require(reply.get('schema') == 'cxc.gpu-stage.v1', 'unexpected schema')
        require(reply.get('stage') == 'resident-session', 'unexpected stage')
        require(reply.get('requested') == 'gpu', 'GPU was not requested')
        require(reply.get('ok') is True, f'{op} failed: {reply}')
        require(reply.get('retainedBytes') == retained,
                f'{op}: expected {retained} retained bytes, got {reply.get("retainedBytes")}')
        operations = reply.get('operations')
        require(isinstance(operations, list) and len(operations) == 1,
                f'{op}: expected one operation')
        result = operations[0]
        require(result.get('op') == op and result.get('ok') is True,
                f'{op}: unexpected operation result {result}')
        return result

    def finish(self):
        self.process.stdin.close()
        status = self.process.wait(timeout=READ_TIMEOUT)
        require(status == 0, f'resident-session exited with status {status}')
        require(not self.pending and not self.process.stdout.read(), 'unexpected reply after close')

    def cleanup(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.selector.close()
        self.process.stdin.close()
        self.process.stdout.close()


def source_material(directory):
    # Use an actual project source file, bounded to fit one hex command.
    preferred = directory / 'dev/src/gpu_compile/resident_session_cli.cpp'
    local = directory / 'resident_session_cli.cpp'
    candidates = [preferred, local]
    source = next((path for path in candidates if path.is_file()), None)
    if source is None:
        source = next((path for path in sorted(directory.rglob('*.cpp'))
                       if path.is_file() and 0 < path.stat().st_size <= MAX_SOURCE_BYTES), None)
    if source is None:
        raise FileNotFoundError(f'No bounded C++ source found under {directory}')
    with source.open('rb') as stream:
        data = stream.read(MAX_SOURCE_BYTES)
    require(bool(data), 'empty C++ source')
    return data


def classify(session, generation, size):
    result = session.operation(f'classify 17 {generation}', size)
    require(result.get('execution') == 'gpu', 'classification did not execute on GPU')
    require(result.get('allocation') == 'gpu', 'classification input was not retained on GPU')
    require(result.get('hostCopyPerformed') is False, 'classification staged its input through host memory')
    require(result.get('byteCount') == size, 'classification byte count mismatch')


def run(stage, directory):
    original = source_material(directory)
    replacement = b'int replacement_value() { return 42; }\n// Updated CUDA session material\n'
    require(original != replacement, 'replacement must change the material')
    session = LiveSession(stage)
    try:
        # Budget is a configuration line and produces no reply. Each subsequent
        # command must flush its own reply while the process remains alive.
        session.send('budget 16384')
        session.operation(f'put 17 1 {original.hex()}', len(original))
        classify(session, 1, len(original))
        session.operation(f'put 17 2 {replacement.hex()}', len(replacement))
        result = session.operation(f'read 17 2 0 {len(replacement)}', len(replacement))
        require(result.get('bytes') == replacement.hex(), 'replacement bytes differ')
        require(bytes.fromhex(result['bytes']) == replacement, 'replacement content differs')
        classify(session, 2, len(replacement))
        other = b'/* constant */'
        total = len(replacement) + len(other)
        session.operation(f'put 18 1 {other.hex()}', total)
        batch = session.operation('classify-batch 17 2 18 1', total)['items']
        require([(item['id'], item['byteCount']) for item in batch] ==
                [(17, len(replacement)), (18, len(other))], 'batch result differs from retained inputs')
        for item in batch:
            require(item['status'] == 'classified' and item['execution'] == item['allocation'] == 'gpu'
                    and item['hostCopyPerformed'] is False, f'GPU batch staged its input: {item}')
        session.operation('drop 18', len(replacement))
        session.operation('drop 17', 0)
        session.operation('close', 0)
        session.finish()
    finally:
        session.cleanup()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage', type=Path, required=True, help='Path to cxc-gpu-stage-cuda')
    parser.add_argument('--directory', type=Path, required=True, help='Project source directory')
    args = parser.parse_args()
    if not sys.platform.startswith('linux'):
        parser.error('this integration test requires Linux')
    run(args.stage.resolve(), args.directory.resolve())


if __name__ == '__main__':
    main()
