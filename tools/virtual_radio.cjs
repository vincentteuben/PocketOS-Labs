'use strict';
// An isolated, deterministic byte transport. No sockets or shared guest memory.
// A byte is admitted to all directly linked RX queues or to none. A rejected
// byte can truncate a NEITH frame; its CRC and delimiter decoder handle that.
const CAPACITY = 4096;
class VirtualRadio {
  constructor(nodes, links, capacity = CAPACITY) {
    if (!Number.isInteger(capacity) || capacity < 1 || capacity > CAPACITY) throw new Error('Invalid radio capacity');
    this.ports = new Map(nodes.map(id => [id, {
      queue: new Uint8Array(capacity), read: 0, count: 0, neighbors: [],
      tx_bytes: 0, tx_rejected: 0, rx_bytes: 0, peak_queue: 0
    }]));
    for (const [a, b] of links) {
      this.ports.get(a).neighbors.push(this.ports.get(b));
      this.ports.get(b).neighbors.push(this.ports.get(a));
    }
  }

  endpoint(id) {
    const port = this.ports.get(id);
    return {
      tx: byte => {
        if (!Number.isInteger(byte) || byte < 0 || byte > 255 || !port.neighbors.length ||
            port.neighbors.some(p => p.count === p.queue.length)) {
          port.tx_rejected++;
          return 0;
        }
        for (const p of port.neighbors) {
          p.queue[(p.read + p.count) % p.queue.length] = byte;
          p.count++;
          p.peak_queue = Math.max(p.peak_queue, p.count);
        }
        port.tx_bytes++;
        return 1;
      },
      rx: () => {
        if (!port.count) return -1;
        const byte = port.queue[port.read];
        port.read = (port.read + 1) % port.queue.length;
        port.count--;
        port.rx_bytes++;
        return byte;
      }
    };
  }

  stats() {
    return Array.from(this.ports, ([node, p]) => ({
      node, tx_bytes: p.tx_bytes, tx_rejected: p.tx_rejected,
      rx_bytes: p.rx_bytes, queued_bytes: p.count, peak_queue: p.peak_queue
    }));
  }
}
module.exports = {VirtualRadio, CAPACITY};
