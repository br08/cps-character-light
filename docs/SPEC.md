# O que construir e por quê

O que o projeto deve fazer, do ponto de vista de quem usa. O como está no [PLANO.md](PLANO.md). Se os dois se contradisserem, pare e pergunte ao usuário.

## Problema

O jogo ilumina a EVE com uma luz própria, que não dá para ajustar. O script CharacterLightControl ajustava, mas depende do UE4SS.

## Objetivo

Ligar, desligar e ajustar essa luz pelo menu do CPS ou pelo F9, sem deixar rastro: o resto da cena não muda, e sem o plugin a luz é a do jogo.

## Fora do escopo

- As outras luzes do jogo.
- Teclas para cada ajuste, como as do script. A única é o F9.

## Critérios de aceite

Aqui estão só as partes de risco, e não tudo o que o plugin faz. Uma parte nova, ou que vá mudar, ganha os cenários dela antes do código.

Cada cenário cita, entre crases, o teste que o confere, pelo arquivo, pelo nome ou pelos dois: `tests/harness.cpp › liga de novo no mesmo brilho`. Enquanto o teste não existe, escreva `a escrever` e a fase. O `scripts/conferir_docs.py` acusa um cenário sem teste ou que cita um que não existe.

### A luz do jogo

**Cenário: descarregar devolve a luz original**

- Dado uma luz com todos os ajustes mudados
- Quando o plugin é descarregado pelo menu
- Então a luz volta a ser, em tudo, a que o jogo criou
- Teste: `tests/harness.cpp › a luz volta a ser a do jogo`

**Cenário: as outras luzes ficam como estão**

- Dado uma fase com a luz da EVE e outra luz do mesmo tipo
- Quando os ajustes são aplicados
- Então só a da EVE muda
- Teste: `tests/harness.cpp › as outras luzes não mudam`

**Cenário: trocar de fase mantém os ajustes**

- Dado uma luz ajustada, que some com a fase
- Quando a fase seguinte traz outra
- Então a nova recebe os mesmos ajustes
- Teste: `tests/harness.cpp › percebe que a luz sumiu` e `tests/harness.cpp › a luz nova recebe os ajustes`

### O motor

**Cenário: sem o motor, o plugin se recusa a carregar**

- Dado um CPS que não informa onde está o motor do jogo
- Quando o plugin carrega
- Então ele devolve 0, sem tocar em nada
- Teste: `tests/harness.cpp › carregar devolve 0`

**Cenário: falta uma função no motor**

- Dado um motor sem a função que muda o reflexo
- Quando o reflexo é ajustado
- Então o valor é escrito direto na luz, e ela é refeita para mostrá-lo
- Teste: `tests/harness.cpp › sem a função, escreve na propriedade e refaz a luz`

### O menu

**Cenário: o plugin não ocupa a barra lateral do menu**

- Dado um CPS que aceita páginas na barra lateral e em Plugins
- Quando o plugin carrega
- Então a única página dele fica em Plugins, e a barra lateral continua sem nada dele
- Teste: `tests/harness.cpp › a única página fica em Plugins`

### A configuração

**Cenário: atualizar o plugin mantém os ajustes**

- Dado um `settings.json` gravado pela versão 1.0.0
- Quando uma versão nova carrega
- Então os ajustes são os que a pessoa deixou
- Teste: `tests/harness.cpp › os ajustes de quem já usava a 1.0.0 continuam valendo` e `tests/harness.cpp › quem deixou a luz desligada continua com ela desligada`

**Cenário: o arquivo está quebrado**

- Dado um `settings.json` que não é um JSON
- Quando o plugin carrega
- Então ele usa o padrão e continua funcionando
- Teste: `tests/harness.cpp › arquivo quebrado: usa o padrão`

**Cenário: um valor está fora do limite**

- Dado um `settings.json` com um valor absurdo ou do tipo errado
- Quando o plugin carrega
- Então o valor fica no limite, ou no padrão se não é um número
- Teste: `tests/harness.cpp › valores absurdos ficam no limite`
