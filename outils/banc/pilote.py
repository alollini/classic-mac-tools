# pilote.py - lance une application Mac PowerPC dans Executor, sans écran, et lui
# envoie des ordres (clic, frappe, copie d'écran) par une prise locale, en JSON.
#
# Sauvé le 28 déc. 2026 par le fil Coordination : c'est la PREMIÈRE version, écrite
# le 25 déc. par le fil « Plume + Iconizer », supprimé depuis. Perdus : les ajouts
# suivants, commun.py et les scénarios p1 à p10, w1 à w3.
# Verbes acceptés par la prise : voir l'option --control dans les sources d'Executor.
# Correctif d'Executor à refaire (mtcrf, PowerCore/src/powerpc.ppcdef : 0x80>>i) et
# options ESSAI, PONT, PORTE : « PlumeWeb - choix techniques.txt ».
import subprocess, socket, json, time, os

EXECUTOR = os.environ.get('EXECUTOR', '/home/claude/outils/executor/build/executor')

class Mac:
    def __init__(self, app, taille='1024x768', bpp='32', trappes=None, extra=()):
        self.s = '/tmp/ex_%d.sock' % os.getpid()
        if os.path.exists(self.s): os.unlink(self.s)
        a = [EXECUTOR, '--headless', '--size', taille, '--bpp', bpp, '--control', 'unix:' + self.s, '--no-suspend-events', *extra]
        if trappes: a += ['--logtraps', '--logtraps-filter', trappes]
        self.journal = open('/tmp/ex_journal.txt', 'w')
        self.p = subprocess.Popen(a + [app], stdout=self.journal, stderr=subprocess.STDOUT)
        for _ in range(200):
            if os.path.exists(self.s): break
            time.sleep(0.05)
        self.c = socket.socket(socket.AF_UNIX); self.c.connect(self.s); self.f = self.c.makefile('rb'); self.n = 0
    def cmd(self, verbe, **k):
        self.n += 1; k.update(id=self.n, cmd=verbe)
        self.c.sendall((json.dumps(k) + '\n').encode()); l = self.f.readline()
        return json.loads(l) if l else None
    def fin(self):
        try: self.p.kill()
        except Exception: pass
