/*
 * Hook do PairIP VmDecryptor.decrypt: salva cada blob decifrado em
 * /data/local/tmp/fcm26-dump/ conforme o jogo o decifra em runtime.
 * Uso: frida -U -f com.goplaygames.fcm26 -l tools/dump_pairip.js
 */
'use strict';

const outDir = '/data/local/tmp/fcm26-dump';
let counter = 0;

function mkdirp(path) {
    try {
        const Process_ = Process;
        void Process_;
    } catch (e) { /* noop */ }
}

Java.perform(function () {
    const File = Java.use('java.io.File');
    const dir = File.$new(outDir);
    if (!dir.exists()) dir.mkdirs();

    const VmDecryptor = Java.use('com.pairip.VmDecryptor');
    VmDecryptor.decrypt.overloads.forEach(function (ov) {
        ov.implementation = function () {
            const result = ov.apply(this, arguments);
            try {
                const name = 'decrypted_' + (counter++) + '.bin';
                const f = File.$new(outDir + '/' + name);
                const fos = Java.use('java.io.FileOutputStream').$new(f);
                // result pode ser byte[] ou outro tipo; só escrevemos byte[]
                if (result !== null && result.length !== undefined) {
                    fos.write(result);
                    fos.close();
                    console.log('[+] salvo ' + name + ' (' + result.length + ' bytes)');
                } else {
                    console.log('[!] decrypt retornou tipo inesperado: ' + (result && result.$className));
                }
            } catch (e) {
                console.log('[!] erro ao salvar: ' + e);
            }
            return result;
        };
    });
    console.log('[*] VmDecryptor.decrypt hookado');
});
