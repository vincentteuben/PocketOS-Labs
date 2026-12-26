'use strict';
// Trusted host allocator. Never use a clock, user node label or JS Number as
// the identity. Collision retries cover reserved and process-issued addresses.
const {randomBytes} = require('node:crypto');
const RESERVED = 0xffffffffffffffffn;

function valid(value) {
  return typeof value === 'bigint' && value > 0n && value < RESERVED;
}

function allocator(entropy = () => randomBytes(8).readBigUInt64BE()) {
  const issued = new Set();
  return () => {
    for (let attempt = 0; attempt < 64; ++attempt) {
      const value = entropy();
      if (valid(value) && !issued.has(value)) {
        issued.add(value);
        return value;
      }
    }
    throw new Error('Unable to allocate a unique PocketOS boot EUID');
  };
}

function format(value) {
  if (!valid(value)) throw new Error('Invalid boot EUID');
  return value.toString(16).padStart(16, '0').toUpperCase().match(/../g).join(':');
}

function words(value) {
  if (!valid(value)) throw new Error('Invalid boot EUID');
  return [Number(value & 0xffffffffn), Number(value >> 32n)];
}

module.exports = {allocateEuid: allocator(), allocator, valid, format, words};
