# Diagramas de arquitetura

Visão geral do robô em dois diagramas, feitos com o [Archify](https://github.com/tt-a1i/archify) (versão 3.3.2, licença Apache 2.0), que desenha diagramas a partir de uma descrição em JSON e confere sozinho sobreposição de caixas, rótulos fora do lugar e setas cruzando componentes. Os detalhes de cada parte continuam no README da raiz; estes diagramas servem de mapa para quem chega ao projeto e de figura para o relatório final.

| Arquivo | Conteúdo |
|---|---|
| [`sistema.svg`](sistema.svg) e [`sistema.html`](sistema.html) | arquitetura do sistema: sensores, chave DIP, os quatro blocos do firmware no ESP32 (rastreador bayesiano, borda e localização, máquina de estados e cinemática), ponte H, motores, as duas fontes de energia e o painel pelo Wi-Fi |
| [`maquina.svg`](maquina.svg) e [`maquina.html`](maquina.html) | caminho principal da máquina de estados (ESPERA, CONTAGEM, BUSCA, MIRA e ATAQUE) com o FLANCO, o LEQUE, a FUGA DA BORDA e o RASTREIO |
| `fontes/sistema.architecture.json` e `fontes/maquina.lifecycle.json` | as descrições que geram os diagramas |

O `.svg` abre direto no GitHub e no navegador. O `.html` é a versão interativa, com tema claro e escuro, zoom e cartões de explicação ao lado do diagrama. A legenda e os botões do visualizador ficam em inglês, porque o Archify ainda não tem tradução para o português; os textos do diagrama estão em português.

## Arquitetura do sistema

![Arquitetura do sistema](sistema.svg)

## Máquina de estados

O diagrama mostra só o caminho principal e as transições mais importantes. A tabela completa de transições, com o DESTRAVA, o ATAQUE_RE e as diferenças entre Rush, Flank e Fan out, fica na seção [Máquina de estados](../../README.md#máquina-de-estados) do README e na entrega [`06_maquinas_de_estados`](../entregas/06_maquinas_de_estados/README.md).

![Máquina de estados](maquina.svg)

## Como refazer

Para mudar um diagrama, a edição vai no JSON de `fontes/`; depois, da raiz do repositório:

```
sh ferramentas/arquitetura/gera.sh
```

O script baixa o Archify no commit usado aqui (em `ferramentas/arquitetura/tmp_archify/`, fora do git), gera o `.html` com as verificações de qualidade e exporta o `.svg`. Os requisitos são git, Node.js 18 ou mais novo e o Chromium do Playwright, usado na verificação no navegador.
