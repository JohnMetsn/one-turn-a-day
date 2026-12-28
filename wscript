#
# This file is the default set of rules to compile a Pebble application.
#
# Feel free to customize this to your needs.
#
import os.path

top = '.'
out = 'build'


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    """
    This method is used to configure your build. ctx.load(`pebble_sdk`) automatically configures
    a build for each valid platform in `targetPlatforms`. Platform-specific configuration: add your
    change after calling ctx.load('pebble_sdk') and make sure to set the correct environment first.
    Universal configuration: add your change prior to calling ctx.load('pebble_sdk').
    """
    ctx.load('pebble_sdk')


def build(ctx):
    ctx.load('pebble_sdk')

    build_worker = os.path.exists('worker_src')
    binaries = []

    cached_env = ctx.env
    for platform in ctx.env.TARGET_PLATFORMS:
        ctx.env = ctx.all_envs[platform]
        ctx.set_group(ctx.env.PLATFORM_NAME)
        app_elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
        # TEST_TIME=HHMMSSDD freezes the clock (emulator screenshots only)
        if os.environ.get('TEST_TIME'):
            ctx.env.append_value('DEFINES', 'TEST_TIME=1' + os.environ['TEST_TIME'])
        # TEST_DIAL=RRGGBB forces a dial colour (emulator screenshots only)
        if os.environ.get('TEST_DIAL'):
            ctx.env.append_value('DEFINES', 'TEST_DIAL=0x' + os.environ['TEST_DIAL'])
        if os.environ.get('CAPTURE'):
            ctx.env.append_value('DEFINES', 'CAPTURE=1')
        # PROFILE=1 logs paint times and looks, SELFTEST=1 compares second ticks with full frames
        for flag in ('PROFILE', 'SELFTEST'):
            if os.environ.get(flag):
                ctx.env.append_value('DEFINES', flag + '=1')
        # TEST_HOURS=0..2 picks the dial, TEST_LOW=1..10 the bottom subdial, TEST_NO_DATE=1 hides the date window, TEST_NO_WORDS=1 hides the words, both in a TEST_DIAL build
        for flag in ('TEST_HOURS', 'TEST_NO_WORDS', 'TEST_LOW', 'TEST_NO_DATE'):
            if os.environ.get(flag):
                ctx.env.append_value('DEFINES', flag + '=' + os.environ[flag])
        # TEST_SUB=0..5 picks the right subdial in a TEST_DIAL build
        if os.environ.get('TEST_SUB'):
            ctx.env.append_value('DEFINES', 'TEST_SUB=' + os.environ['TEST_SUB'])
        ctx.pbl_build(source=ctx.path.ant_glob('src/c/**/*.c'), target=app_elf, bin_type='app')

        if build_worker:
            worker_elf = '{}/pebble-worker.elf'.format(ctx.env.BUILD_DIR)
            binaries.append({'platform': platform, 'app_elf': app_elf, 'worker_elf': worker_elf})
            ctx.pbl_build(source=ctx.path.ant_glob('worker_src/c/**/*.c'),
                          target=worker_elf,
                          bin_type='worker')
        else:
            binaries.append({'platform': platform, 'app_elf': app_elf})
    ctx.env = cached_env

    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=binaries,
                   js=ctx.path.ant_glob(['src/pkjs/**/*.js',
                                         'src/pkjs/**/*.json']),
                   js_entry_file='src/pkjs/index.js')
