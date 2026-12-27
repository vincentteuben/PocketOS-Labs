'use strict';
// Trusted local backend. The guest has no filesystem import and remote JSON
// cannot choose a path, acquire a lock or request a snapshot/restore.
const fs = require('node:fs');
const path = require('node:path');
const {randomBytes} = require('node:crypto');
const SIZE = 12;

function withRegistryStore(filename, run) {
  const file = path.resolve(filename);
  const dir = path.dirname(file);
  const lock = file + '.lock';
  const fd = fs.openSync(lock, 'wx', 0o600);
  try {
    let state = null;
    try {
      const input = fs.openSync(file, fs.constants.O_RDONLY | fs.constants.O_NOFOLLOW | fs.constants.O_NONBLOCK);
      try {
        const info = fs.fstatSync(input);
        if (!info.isFile() || info.size !== SIZE) throw Error('Invalid registry snapshot size');
        state = fs.readFileSync(input);
        if (state.length !== SIZE) throw Error('Invalid registry snapshot size');
      } finally { fs.closeSync(input); }
    } catch (error) {
      if (error.code !== 'ENOENT') throw error;
    }
    function save(bytes) {
      if (!Buffer.isBuffer(bytes) || bytes.length !== SIZE) throw Error('Invalid native registry snapshot');
      const temporary = file + '.tmp-' + randomBytes(8).toString('hex');
      const out = fs.openSync(temporary, 'wx', 0o600);
      try {
        try { fs.writeFileSync(out, bytes); fs.fsyncSync(out); }
        finally { fs.closeSync(out); }
        fs.renameSync(temporary, file);
        const parent = fs.openSync(dir, fs.constants.O_RDONLY | fs.constants.O_DIRECTORY);
        try { fs.fsyncSync(parent); } finally { fs.closeSync(parent); }
      } finally {
        try { fs.unlinkSync(temporary); } catch (error) { if (error.code !== 'ENOENT') throw error; }
      }
    }
    return run({state, save});
  } finally {
    fs.closeSync(fd);
    fs.unlinkSync(lock);
  }
}
module.exports = {withRegistryStore};
