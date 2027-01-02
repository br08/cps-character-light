# SDK do CPS 1.2.0, só a parte aberta

Cópia sem mudanças de `include/`, `cpp/`, `third_party/json.hpp`, `LICENSE` e `THIRD_PARTY_NOTICES.md` do SDK do CPS
1.2.0, de n0ted, baixado do Nexus. Está aqui para o GitHub compilar e testar o plugin em cada PR.

- **Licença:** MIT, no [LICENSE](LICENSE). O `json.hpp` também é MIT, e traz a dele no começo do arquivo.
- **O que ficou de fora:** o `cps_pack.exe`, que não é aberto e por isso não pode estar num repositório público, e o
  Dear ImGui e as fontes, que o plugin não usa. O [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) é o do SDK
  inteiro e cita também essas partes.
- **Não mude nada aqui.** Ao trocar de versão, copie de novo os mesmos arquivos do zip e siga a regra do SDK no
  [AGENTS.md](../../AGENTS.md).
