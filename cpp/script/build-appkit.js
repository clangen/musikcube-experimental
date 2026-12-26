/* stage the AppKit example with the SDK, and the chooser when a complete
standalone distribution is available. both bundles run independently of bin/. */
const { accessSync, constants, copyFileSync, cpSync, mkdirSync, rmSync, statSync } = require('node:fs');
const { join, resolve } = require('node:path');
const { parseArgs } = require('node:util');
const { run } = require('../../script/build-common');

const root = resolve(__dirname, '../..');
const source = join(root, 'cpp/appkit');
const build = join(root, 'build/appkit');
const out = join(root, 'bin');
const themes = join(root, 'cpp/wtl/themes');
const icon = join(build, 'resources/musikcube.icns');
const executable = join(out, 'musikcube-appkit');

function sign(file) {
    run('codesign', ['--force', '--sign', '-', file], root);
}

function stageBundle(app, runtime, launcher) {
    const contents = join(app, 'Contents');
    const binaries = join(contents, 'MacOS');
    const resources = join(contents, 'Resources');
    const plist = join(contents, 'Info.plist');

    /* a removed plugin must not survive a rebuild. */
    rmSync(app, { recursive: true, force: true });
    mkdirSync(binaries, { recursive: true });
    const files = ['libmusikcore.dylib', 'lib', 'plugins'];
    if (launcher) {
        files.push('musikcube', 'musikcubed', 'themes', 'locales', 'share/terminfo');
    }
    for (const file of files) {
        cpSync(join(runtime, file), join(resources, 'musikcore', file), { recursive: true, verbatimSymlinks: true });
    }
    cpSync(themes, join(resources, 'themes'), { recursive: true });
    copyFileSync(icon, join(resources, 'musikcube.icns'));
    copyFileSync(executable, join(binaries, 'musikcube'));
    copyFileSync(join(source, 'Info.plist'), plist);

    if (launcher) {
        const name = 'musikcube-launcher';
        run('strip', ['-o', join(binaries, name), join(build, name)], root);
        run('plutil', ['-replace', 'CFBundleExecutable', '-string', name, plist], root);
        run('plutil', ['-replace', 'CFBundleIdentifier', '-string', 'io.musikcube.launcher', plist], root);
    }
    sign(app);
    run('codesign', ['--verify', '--deep', '--strict', app], root);
    console.log('Staged ' + app);
}

module.exports = function buildAppKit(args) {
    const { values } = parseArgs({ args, options: { sdk: { type: 'string' }, standalone: { type: 'string' } } });
    const sdk = resolve(values.sdk || process.env.MUSIKCORE_SDK || join(root, 'build/sdk'));
    const runtime = join(sdk, 'share/musikcube');
    const standalone = values.standalone && resolve(values.standalone);
    if (standalone) {
        for (const name of ['musikcube', 'musikcubed']) {
            const file = join(standalone, name);
            if (!statSync(file, { throwIfNoEntry: false })?.isFile()) {
                throw new Error(`--standalone requires an extracted macOS distribution. Missing ${file}`);
            }
            accessSync(file, constants.X_OK);
        }
    }

    run('cmake', ['-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release', '-DMUSIKCORE_SDK=' + sdk], root);
    run('cmake', ['--build', build, '--config', 'Release', '--parallel'], root);
    run('cmake', ['-E', 'copy_directory', runtime, join(out, 'musikcore')], root);
    run('strip', ['-o', executable, join(build, 'musikcube-appkit')], root);
    sign(executable);
    cpSync(themes, join(out, 'resources/wtl/themes'), { recursive: true });
    copyFileSync(icon, join(out, 'resources/musikcube.icns'));
    console.log('Staged ' + executable);

    stageBundle(join(out, 'musikcube.app'), runtime, false);
    if (standalone) {
        stageBundle(join(out, 'launcher/musikcube.app'), standalone, true);
    }
};
