"""python3 .claude/hooks/caminhos_protegidos_test.py. Não roda nenhum dos comandos: só vê o que o hook responde."""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HOOK = Path(__file__).with_name("caminhos_protegidos.py")


class Protegidos(unittest.TestCase):
    def setUp(self):
        pasta = tempfile.TemporaryDirectory()
        self.addCleanup(pasta.cleanup)
        self.raiz = Path(os.path.realpath(pasta.name))
        (self.raiz / ".claude").mkdir()
        self.lista([{"caminho": "/srv/producao", "motivo": "É o site no ar."}, {"caminho": "~/backups do site"}, {"caminho": "gerados"}])

    def lista(self, caminhos):
        (self.raiz / ".claude" / "protegidos.json").write_text(json.dumps({"caminhos": caminhos}), encoding="utf-8")

    def resposta(self, ferramenta, entrada, pasta=None):
        chamada = {"hook_event_name": "PreToolUse", "tool_name": ferramenta, "tool_input": entrada, "cwd": str(pasta or self.raiz)}
        r = subprocess.run([sys.executable, "-I", str(HOOK)], input=json.dumps(chamada), capture_output=True, text=True, check=True,
                           env={**os.environ, "CLAUDE_PROJECT_DIR": str(self.raiz)})
        return json.loads(r.stdout)["hookSpecificOutput"]["permissionDecisionReason"] if r.stdout.strip() else None

    def test_mudar_pergunta(self):
        for comando in ("rm -rf /srv/producao/a", "cp a.txt /srv/producao/", "echo x > /srv/producao/a", "echo x >> gerados/a", "cd /srv/producao && rm a",
                        "cd /srv && rm -r producao", "ls /srv/producao; ./publicar.sh --destino=/srv/producao", "rm \"$HOME/backups do site/a\"",
                        "rm ~/backups\\ do\\ site/a", "find /srv/producao -name x -delete", "python3 -c \"open('/srv/producao/a', 'w')\"",
                        "sudo mv /srv/producao /srv/velha", "ls /srv/producao | xargs rm", "find /srv/producao -print0 | xargs -0 -n 1 rm", "ls /srv/producao | while read a; do rm $a; done", "cat a | tee /srv/producao/a", "echo $(rm /srv/producao/a)",
                        "X=1 sed -i s/a/b/ /srv/producao/a", "rsync -a --delete . servidor:/srv/producao"):
            with self.subTest(comando):
                self.assertIsNotNone(self.resposta("Bash", {"command": comando}))

    def test_ler_e_mudar_outro_lugar_passa(self):
        for comando in ("ls /srv/producao", "cat /srv/producao/a | grep x", "grep -r x /srv/producao 2>/dev/null", "ls /srv/producao 2>&1 | head",
                        "rm -rf /srv/producao-antiga", "find /srv/producao -print0 | xargs -0 grep x", "cat /srv/producao/a | python3 -m json.tool", "rm a.txt", "echo x > b.txt", "cd /srv/producao && ls", "find gerados -name x", "npm test && git push"):
            with self.subTest(comando):
                self.assertIsNone(self.resposta("Bash", {"command": comando}))

    def test_editar(self):
        self.assertIn("É o site no ar.", self.resposta("Write", {"file_path": "/srv/producao/a"}))
        self.assertIsNotNone(self.resposta("Edit", {"file_path": str(self.raiz / "gerados" / "a")}))
        self.assertIsNone(self.resposta("Edit", {"file_path": str(self.raiz / "src" / "a")}))

    def test_um_atalho_para_dentro_tambem_pergunta(self):
        (self.raiz / "gerados").mkdir()
        (self.raiz / "atalho").symlink_to(self.raiz / "gerados")
        self.assertIsNotNone(self.resposta("Edit", {"file_path": str(self.raiz / "atalho" / "a")}))
        self.assertIsNotNone(self.resposta("Bash", {"command": "rm atalho/a"}))

    def test_com_a_pasta_atual_la_dentro(self):
        (self.raiz / "gerados").mkdir()
        self.assertIsNotNone(self.resposta("Bash", {"command": "rm a"}, self.raiz / "gerados"))
        self.assertIsNone(self.resposta("Bash", {"command": "ls"}, self.raiz / "gerados"))

    def test_uma_lista_ilegivel_pergunta_sempre(self):
        (self.raiz / ".claude" / "protegidos.json").write_text("{", encoding="utf-8")
        self.assertIsNotNone(self.resposta("Bash", {"command": "ls"}))


if __name__ == "__main__":
    unittest.main()
