'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const lcd = require('../../drivers/legacy/lcd_device');
const captured = [];
const hid = {async write(b) {
    assert.equal(b.length,4105);
    assert.equal(b[0],0);
    captured.push(Buffer.from(b.slice(1)));
}};
async function test() {
    const data = new Uint16Array(54400);
    for(let y=0;y<320;y++) for(let x=0;x<170;x++)
        data[(169-x)*320+y]=(y*170+x)*173+97;
    await lcd.set_orientation(hid,true);
    await lcd.redraw(hid,{data});
    global.Date = class extends Date { constructor() { super(2026,0,1,23,59,48); } };
    await lcd.heartbeat(hid);
    const c = fs.readFileSync('build/reports.bin');
    assert.equal(c.length,29*4104);
    captured.forEach((b,i)=>assert.ok(c.subarray(i*4104,(i+1)*4104).equals(b),'Mismatch at report '+i));
    console.log('Orientation, 27 chunks, heartbeat match original HID output byte for byte');
}
test().catch(e=>{console.error(e);process.exitCode=1;});
