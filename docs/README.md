# Documentação

Guia de leitura da documentação do Microclima IoT. Os documentos são curtos e independentes; os diagramas são Mermaid (renderizados pelo GitHub) ou imagens em [`img/`](img), geradas pelos scripts em [`img/gerar/`](img/gerar) e [`../hardware/modelos/renderizar.py`](../hardware/modelos/renderizar.py).

## Por onde começar

```mermaid
flowchart TD
    R["README do projeto<br/>visão geral e 14 perguntas do MVP"] --> A["arquitetura.md<br/>como o firmware e a nuvem se organizam"]
    A --> H["hardware/ligacoes.md<br/>esquema elétrico e pinos"]
    A --> M["topicos-mqtt.md<br/>contrato de dados"]
    H --> C["configuracao.md → calibracao.md<br/>colocar em operação"]
    M --> V["instalacao-vps.md<br/>subir a nuvem"]
    V --> AP["app-clima.md<br/>app do celular (opcional)"]
    C --> T["testes.md<br/>validar e registrar em evidencias/"]
    V --> T
    T --> O["funcionamento-offline.md<br/>o que acontece sem internet"]
    T --> K["cronograma.md<br/>quando cada coisa acontece"]
    K --> P["pendencias.md<br/>o que falta, item a item"]
```

## Documentos

| Documento | Para quem | Responde |
|---|---|---|
| [arquitetura.md](arquitetura.md) | quem vai ler ou alterar o firmware | Como as duas tarefas se dividem, módulos, estados de cada vaso, medições no InfluxDB, decisões de projeto |
| [topicos-mqtt.md](topicos-mqtt.md) | quem integra ou audita os dados | Tópicos, QoS, retenção, formato JSON de cada mensagem, catálogo de eventos, comando remoto |
| [configuracao.md](configuracao.md) | quem opera o sistema | Primeiro acesso, parâmetros por vaso e gerais, validação, reservatório, API REST |
| [calibracao.md](calibracao.md) | quem instala nos vasos | Calibrar sensores, vazão das bombas, reserva da boia, verificar a estimativa |
| [funcionamento-offline.md](funcionamento-offline.md) | quem avalia a robustez | Fila write-ahead, reenvio sem duplicação, relógio, reconexão, falta de energia |
| [testes.md](testes.md) | quem valida o MVP | Testes unitários, integração da nuvem, bancada T1–T12 e o teste de 72 h |
| [instalacao-vps.md](instalacao-vps.md) | quem administra o servidor | DNS, Caddy compartilhado, certificados, firewall, cron, operação, limitações |
| [app-clima.md](app-clima.md) | quem usa ou instala o app do celular | Arquitetura do PWA e do backend, telas, regar agora, segurança, API, instalação e notificações |
| [cronograma.md](cronograma.md) | equipe e avaliadores | Semanas, marcos, riscos e o plano caso os componentes atrasem |
| [pendencias.md](pendencias.md) | equipe | Lista exata do que falta: hardware, testes, documentação, servidor; cada item com dependência e semana |
| [relatorio-final.md](relatorio-final.md) | avaliadores | Relatório final: objetivos, arquitetura, testes com resultados, capturas, problemas encontrados, limitações e o teste de 72 h |
| [handoff.md](handoff.md) | referência | Especificação original: objetivo, escopo, critérios de sucesso |
| [../hardware/ligacoes.md](../hardware/ligacoes.md) | quem monta a bancada | Esquema de ligações, opções de driver, boia à prova de falha, checklist |
| [../hardware/lista-componentes.md](../hardware/lista-componentes.md) | quem compra | Eletrônica, hidráulica, ferramentas, consumo |
| [../hardware/cabeca-modular.md](../hardware/cabeca-modular.md) | quem imprime em 3D | Função da peça, requisitos, modelo paramétrico e STL |
| [../evidencias/README.md](../evidencias/README.md) | quem registra testes | Como documentar um teste e o que já foi registrado |

## Convenções

- **Português** em todo o repositório, inclusive comentários de código e mensagens de commit.
- **Termos em código** (`limite_seco`, `ts_ms`, `pio run`) sempre em monoespaçado; são os mesmos nomes do firmware, da página e do Telegraf.
- **Valores numéricos** com unidade e, quando são padrão configurável, com a faixa aceita.
- Cada teste descrito em [testes.md](testes.md) gera um arquivo em [`../evidencias/`](../evidencias) pelo [modelo](../evidencias/modelo-teste.md).
- Segredos (Wi-Fi, senhas, tokens, certificados privados) nunca entram no Git: ver `.gitignore`.
