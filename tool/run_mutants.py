import json, subprocess, sys, os, threading, queue
BASE='/Users/dj/src/sim_h83003/bernina_artista180'
DUMP='EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin'
SNAP='/tmp/mutsnap'
NW=5
MUT = json.load(open(sys.argv[1]))
base_spec = json.load(open(BASE+'/EmbroideryModule/application/frame_routines.json'))

def worker_spec(i):
    sp = dict(base_spec)
    sp['rebuiltImage'] = '/tmp/emb_merged%d.bin' % i
    sp['symbols'] = '/tmp/mutw%d/EmbroideryModule/application/app.sym' % i
    p = '/tmp/mut_spec%d.json' % i
    json.dump(sp, open(p,'w'))
    return p

SRC = ('app_angle.c', 'app_geom.c', 'app_float.c', 'app_place.c', 'app_arm.c', 'app_move.c',
       'app_outline.c', 'app_hub.c', 'app_fit.c', 'app_curl.c', 'app_group.c', 'app_join.c', 'app_pass.c', 'app_trig.c', 'app_curve.c', 'app_extent.c', 'app_poll.c', 'app_link.c', 'app_sew.c', 'app_frame.c')


def build(i):
    app = '/tmp/mutw%d/EmbroideryModule/application' % i
    # cp -R gives every copied file the same mtime to the second, and make
    # compares mtimes at that granularity -- so a source rewritten in the
    # same second as its own object file is silently NOT rebuilt, and the
    # run measures the previous binary. Delete the objects instead of
    # trusting the timestamps.
    for f in SRC:
        for junk in (f[:-2] + '.o', 'app.elf', 'app_code.bin',
                     'app_low.bin', 'app.sym'):
            try:
                os.remove(app + '/' + junk)
            except OSError:
                pass
    r = subprocess.run('make', cwd=app, shell=True, capture_output=True, text=True)
    if r.returncode: return False, r.stdout+r.stderr
    r = subprocess.run('%s/mergeapp -a %s/app_low.bin -c %s/app_code.bin -m %s -o /tmp/emb_merged%d.bin'
                       % (app, app, app, DUMP, i), cwd=BASE, shell=True, capture_output=True, text=True)
    return r.returncode == 0, r.stdout+r.stderr

def run(i, spec):
    r = subprocess.run('dart run ../tool/compare_routines.dart '+spec, cwd=BASE,
                       shell=True, capture_output=True, text=True)
    for line in r.stdout.splitlines():
        if 'passed,' in line: return line.strip()
    return 'NO SUMMARY ' + (r.stdout[-300:]+r.stderr[-300:]).replace('\n',' ')

q = queue.Queue()
for k, m in enumerate(MUT): q.put((k, m))
out = [None]*len(MUT)
lock = threading.Lock()

def go(i):
    spec = worker_spec(i)
    app = '/tmp/mutw%d/EmbroideryModule/application' % i
    while True:
        try: k, m = q.get_nowait()
        except queue.Empty: return
        for f in SRC:
            subprocess.run(['cp', SNAP+'/'+f, app+'/'+f], check=True)
        path = app+'/'+m['file']
        s = open(path).read()
        if s.count(m['from']) != 1:
            out[k] = (m['name'], 'BAD PATTERN %d' % s.count(m['from'])); continue
        open(path,'w').write(s.replace(m['from'], m['to'], 1))
        ok, log = build(i)
        if not ok:
            out[k] = (m['name'], 'BUILD FAIL ' + log[-200:].replace('\n',' ')); continue
        out[k] = (m['name'], run(i, spec))
        with lock:
            print('%-58s %s' % out[k], flush=True)

ts = [threading.Thread(target=go, args=(i,)) for i in range(1, NW+1)]
for t in ts: t.start()
for t in ts: t.join()
with open('/tmp/negang_sorted.txt','w') as fh:
    for nm, r in out: fh.write('%-58s %s\n' % (nm, r))
print('ALLDONE')
