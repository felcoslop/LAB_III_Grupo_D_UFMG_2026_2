"""Diagramas de blocos do relatório final, todos no estilo comum de estilo.py:
alimentação (eletrico_alimentacao), tratamento das leituras (fw_sensores), ciclo do rastreador
(fw_rastreador_ciclo) e cinemática (fw_cinematica).
Uso, da raiz: python3 ferramentas/entregas/relatorio/diagramas.py doc/entregas/07_relatorio_final"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from estilo import COR, SETA, CINZA, TINTA, inicio, grupo, no, seta, etiqueta, legenda, salva, texto

OUT = sys.argv[1]


# ============================================================ alimentação
def alimentacao():
    W, H = 1200, 670
    s = inicio(W, H, 'Alimentação do robô',
               'Potência e lógica em circuitos separados, ligados apenas pelo terra comum')
    # potência
    s.append(grupo(20, 100, 1160, 225, 'pot', 'CIRCUITO DE POTÊNCIA · 12 V'))
    s.append(no(40, 140, 170, 110, 'pot', 'Bateria 3S', ['3 × LG 3200', '11,1 V nominais']))
    s.append(no(280, 140, 160, 110, 'pot', 'BMS 3S', ['20 A, proteção', 'de carga e descarga']))
    s.append(no(510, 140, 160, 110, 'pot', 'Chave', ['liga/desliga', 'dos motores']))
    s.append(no(740, 140, 175, 110, 'pot', 'Ponte H', ['HW-956', 'VM de 3 a 18 V']))
    s.append(no(985, 125, 175, 76, 'pot', 'Motor esquerdo', ['JGB37-520']))
    s.append(no(985, 215, 175, 76, 'pot', 'Motor direito', ['JGB37-520']))
    s.append(seta([(210, 195), (278, 195)], COR['pot'], 'B+ e B−', (244, 184)))
    s.append(seta([(440, 195), (508, 195)], COR['pot'], 'P+', (474, 184)))
    s.append(seta([(670, 195), (738, 195)], COR['pot'], 'VM', (704, 184)))
    s.append(seta([(915, 180), (983, 163)], COR['pot'], 'saída A', (944, 158)))
    s.append(seta([(915, 215), (983, 253)], COR['pot'], 'saída B', (938, 258)))
    s.append(seta([(360, 250), (360, 292), (790, 292), (790, 253)], COR['pot'], 'P− direto ao GND da ponte H', (575, 296)))
    # lógica
    s.append(grupo(20, 375, 1160, 225, 'log', 'CIRCUITO LÓGICO · 5 V E 3,3 V'))
    s.append(no(40, 430, 170, 110, 'log', 'Célula 18650', ['íon de lítio', '3,0 a 4,2 V']))
    s.append(no(280, 430, 190, 110, 'log', 'Battery Shield V3', ['chave da lógica', 'saída USB-A']))
    s.append(no(540, 430, 160, 110, 'log', 'Cabo USB', ['USB-A para', 'USB-C']))
    s.append(no(770, 430, 160, 110, 'log', 'Extensora', ['regulador', 'de 3,3 V']))
    s.append(no(985, 405, 175, 80, 'log', 'ESP32', ['DevKit V1']))
    s.append(no(985, 500, 175, 84, 'log', 'Sensores', ['VL53L0X, TCRT5000', 'DIP e botão']))
    s.append(seta([(210, 485), (278, 485)], COR['log'], '3,7 V', (244, 474)))
    s.append(seta([(470, 485), (538, 485)], COR['log'], '5 V', (504, 474)))
    s.append(seta([(700, 485), (768, 485)], COR['log'], '5 V', (734, 474)))
    s.append(seta([(930, 470), (983, 447)], COR['log'], '5 V', (952, 448)))
    s.append(seta([(930, 505), (983, 538)], COR['log'], '3,3 V', (948, 540)))
    # ligações entre os circuitos
    s.append(seta([(850, 253), (850, 428)], COR['terra'], None, tracejado='8 5', duas=True))
    s.append(etiqueta(842, 352, 'terra comum (GND)', TINTA, anchor='end', peso='bold'))
    s.append(seta([(1072, 403), (1072, 350), (895, 350), (895, 253)], COR['roxo'], None, tracejado='2 5', sw=2.6))
    s.append(etiqueta(985, 354, 'IN1 a IN4 (PWM)', COR['roxo'], peso='bold'))
    s.append(legenda(40, 648, [('pot', 'caixa', 'potência dos motores'), ('log', 'caixa', 'lógica, sensores e ESP32'),
                               ('terra', 'trac', 'terra comum'), ('roxo', 'pont', 'sinal de controle')]))
    s.append('</svg>')
    salva(OUT, 'eletrico_alimentacao', ''.join(s))


# ============================================================ tratamento das leituras
def sensores():
    W, H = 1000, 790
    s = inicio(W, H, 'Tratamento de cada leitura dos sensores de distância',
               'Sete etapas em sequência; a leitura descartada vira "nada à vista" ou "sem informação"')
    s.append(no(40, 95, 300, 72, 'cinza', 'Leitura crua do VL53L0X', ['distância, sinal e status'], fundo='#f4f6f7'))
    w, h = 205, 118
    xs = [40, 280, 520, 760]
    y1, y2 = 225, 450
    etapas = [('Status do chip', ['medida completa;', 'perto, só até 6 cm'], 'pot'),
              ('Fundo', ['peça do próprio robô', 'aprendida no dojô'], 'roxo'),
              ('Sinal mínimo', ['retorno mais fraco', 'que o do chão'], 'pot'),
              ('Confirmação', ['duas medidas na', 'mesma distância'], 'roxo'),
              ('Calibração', ['z = g · bruto + o', 'dois pontos'], None),
              ('Mediana de três', ['elimina uma', 'leitura falsa'], None),
              ('Dentro do dojô?', ['localização e', 'borda traseira'], 'roxo')]
    pos = [(xs[0], y1), (xs[1], y1), (xs[2], y1), (xs[3], y1), (xs[3], y2), (xs[2], y2), (xs[1], y2)]
    for i, ((t, d, desc), (x, y)) in enumerate(zip(etapas, pos)):
        s.append(no(x, y, w, h, 'log', t, d, num=i + 1))
        if desc:
            c = COR[desc]
            rot = 'nada à vista' if desc == 'pot' else 'sem informação'
            s.append(seta([(x + w / 2, y + h + 2), (x + w / 2, y + h + 30)], c, None, tracejado='6 4', sw=2))
            s.append(etiqueta(x + w / 2, y + h + 50, rot, c, peso='bold'))
    s.append(seta([(190, 167), (190, 223)], COR['cinza']))
    for i in range(3):
        s.append(seta([(xs[i] + w, y1 + h / 2), (xs[i + 1] - 2, y1 + h / 2)], COR['log']))
    s.append(seta([(xs[3] + w, y1 + h / 2), (xs[3] + w + 20, y1 + h / 2), (xs[3] + w + 20, y2 + h / 2), (xs[3] + w + 2, y2 + h / 2)], COR['log']))
    for i in (3, 2):
        s.append(seta([(xs[i], y2 + h / 2), (xs[i - 1] + w + 2, y2 + h / 2)], COR['log']))
    s.append(no(40, y2, 205, h, 'out', 'Rastreador', ['"está a z" ou', '"nada no cone"'], fundo='#fff5eb'))
    s.append(seta([(xs[1], y2 + h / 2), (247, y2 + h / 2)], COR['out']))
    s.append(texto(40, 662, 'O que significa cada descarte para o rastreador', 17, 'bold', 'start', TINTA))
    s.append(no(40, 680, 445, 90, 'pot', 'nada à vista',
                ['o sensor mediu e não há oponente no cone:', 'o meio do cone fica menos provável']))
    s.append(no(515, 680, 445, 90, 'roxo', 'sem informação',
                ['a leitura não é confiável (peça do robô,', 'alvo sem confirmação ou fora do dojô): mapa igual']))
    s.append('</svg>')
    salva(OUT, 'fw_sensores', ''.join(s))


# ============================================================ ciclo do rastreador
def ciclo():
    W, H = 1000, 780
    s = inicio(W, H, 'Ciclo do rastreador bayesiano',
               'Um passo a cada medida dos sensores, cerca de 20 ms, na tarefa do núcleo 0')
    w, h = 340, 140
    P = {'pred': (100, 205), 'corr': (560, 205), 'rest': (560, 445), 'est': (100, 445)}
    s.append(no(*P['pred'], w, h, 'log', 'Predição',
                ['oponente anda até 1,5 m/s', 'mapa gira junto com o robô', 'existência +0,2 % e −1 %'], num=1))
    s.append(no(*P['corr'], w, h, 'ok', 'Correção',
                ['cada célula × verossimilhança', 'de cada sensor; sem leitura,', 'o meio do cone fica improvável'], num=2))
    s.append(no(*P['rest'], w, h, 'pot', 'Restrições',
                ['corpo do robô e fora do dojô', 'com probabilidade zero', '0,3 % espalhado no mapa'], num=3))
    s.append(no(*P['est'], w, h, 'out', 'Estimativa',
                ['pico e média em ±18° e ±10 cm', 'ângulo, distância e incerteza', 'visto com existência > 0,5'], num=4))
    s.append(seta([(440, 275), (558, 275)]))
    s.append(seta([(730, 345), (730, 443)]))
    s.append(seta([(560, 515), (442, 515)]))
    s.append(seta([(100, 515), (70, 515), (70, 275), (98, 275)]))
    s.append(texto(500, 392, 'repete a cada', 15.5, 'normal', 'middle', CINZA, 'font-style="italic"'))
    s.append(texto(500, 412, 'medida', 15.5, 'normal', 'middle', CINZA, 'font-style="italic"'))
    s.append(no(100, 95, w, 66, 'cinza', 'Giro do robô', ['estimado pela cinemática'], fundo='#f4f6f7'))
    s.append(no(560, 95, w, 66, 'cinza', 'Leituras tratadas', ['dos sete sensores'], fundo='#f4f6f7'))
    s.append(no(560, 640, w, 66, 'cinza', 'Localização no dojô', ['filtro de partículas'], fundo='#f4f6f7'))
    s.append(no(100, 640, w, 66, 'out', 'Máquina de estados', ['visto, centro, caixa, confirmado'], fundo='#fff5eb'))
    s.append(seta([(270, 161), (270, 203)], COR['cinza'], tracejado='6 4'))
    s.append(seta([(730, 161), (730, 203)], COR['cinza'], tracejado='6 4'))
    s.append(seta([(730, 640), (730, 587)], COR['cinza'], tracejado='6 4'))
    s.append(seta([(270, 585), (270, 638)], COR['out']))
    s.append(legenda(100, 752, [('cinza', 'trac', 'dado de outro módulo'), ('out', 'linha', 'resultado para a máquina de estados')], passo=50))
    s.append('</svg>')
    salva(OUT, 'fw_rastreador_ciclo', ''.join(s))


# ============================================================ cinemática
def cinematica():
    W, H = 1000, 880
    s = inicio(W, H, 'Cinemática e acionamento das rodas',
               'Do avanço e do giro pedidos pelo estado até o PWM de cada roda')
    s.append(grupo(20, 100, 960, 335, 'ok', 'COMANDO · A CADA VOLTA DO LAÇO'))
    w, h = 270, 112
    xs = [45, 365, 685]
    y1, y2 = 135, 295
    s.append(no(xs[0], y1, w, h, 'ok', 'Pedido do estado', ['avanço v e giro ω']))
    s.append(no(xs[1], y1, w, h, 'ok', 'Desaturação', ['no limite da roda, o', 'avanço cai e o giro fica'], num=1))
    s.append(no(xs[2], y1, w, h, 'ok', 'Limitador', ['aceleração até 6 m/s²', 'fuga da borda sem limite'], num=2))
    s.append(no(xs[2], y2, w, h, 'ok', 'Cinemática inversa', ['vE = v − ω·B/2', 'vD = v + ω·B/2'], num=3))
    s.append(no(xs[1], y2, w, h, 'ok', 'Feed-forward', ['u = kS·sinal(v)', '+ kV·v + kA·a'], num=4))
    s.append(no(xs[0], y2, w, h, 'pot', 'PWM de cada roda', ['u ÷ tensão no motor']))
    s.append(seta([(xs[0] + w, y1 + h / 2), (xs[1] - 2, y1 + h / 2)], COR['ok']))
    s.append(seta([(xs[1] + w, y1 + h / 2), (xs[2] - 2, y1 + h / 2)], COR['ok']))
    s.append(seta([(xs[2] + w / 2, y1 + h), (xs[2] + w / 2, y2 - 2)], COR['ok']))
    s.append(seta([(xs[2], y2 + h / 2), (xs[1] + w + 2, y2 + h / 2)], COR['ok']))
    s.append(seta([(xs[1], y2 + h / 2), (xs[0] + w + 2, y2 + h / 2)], COR['ok']))
    # acionamento e estimativa
    s.append(grupo(20, 480, 960, 330, 'cinza', 'ACIONAMENTO E ESTIMATIVA', direita=True))
    s.append(no(45, 515, 270, 90, 'pot', 'Ponte H e motores', ['HW-956 e JGB37-520']))
    s.append(seta([(180, y2 + h), (180, 513)], COR['pot'], 'PWM de 1 kHz', (240, 462)))
    s.append(no(365, 515, 590, 90, 'cinza', 'Modelo inverso do motor', ['atraso de 60 ms: avanço, giro e aquecimento']))
    s.append(seta([(315, 560), (363, 560)], COR['cinza'], tracejado='6 4'))
    for x, w_, t, d in [(365, 180, 'Rastreador', 'gira o mapa'), (562, 180, 'Localização', 'move as partículas'),
                        (759, 196, 'Limite térmico', 'PWM 70 % acima de 60 K')]:
        s.append(no(x, 690, w_, 80, 'cinza', t, [d]))
        s.append(seta([(x + w_ / 2, 605), (x + w_ / 2, 688)], COR['cinza'], tracejado='6 4'))
    # robô diferencial
    CX, CY = 180, 725
    s.append(f'<rect x="{CX - 46}" y="{CY - 44}" width="92" height="78" rx="6" fill="#263238"/>')
    for sx in (-1, 1):
        s.append(f'<rect x="{CX + sx * 58 - 9}" y="{CY - 14}" width="18" height="40" rx="4" fill="#ffca28" stroke="#5d4037" stroke-width="1.2"/>')
    s.append(f'<line x1="{CX - 58}" y1="{CY + 6}" x2="{CX + 58}" y2="{CY + 6}" stroke="#fff" stroke-width="1.4" stroke-dasharray="4 3"/>')
    s.append(seta([(CX - 58, CY - 16), (CX - 58, CY - 50)], COR['log'], sw=2.6))
    s.append(seta([(CX + 58, CY - 16), (CX + 58, CY - 72)], COR['log'], sw=2.6))
    s.append(texto(CX - 70, CY - 34, 'vE', 17, 'bold', 'end', COR['log']))
    s.append(texto(CX + 70, CY - 52, 'vD', 17, 'bold', 'start', COR['log']))
    s.append(seta([(CX - 58, CY + 52), (CX + 58, CY + 52)], TINTA, sw=1.4, duas=True))
    s.append(texto(CX, CY + 76, 'bitola B = 12,68 cm', 15, 'normal', 'middle', TINTA))
    s.append(f'<path d="M{CX - 22},{CY - 56} A30,30 0 0 1 {CX + 22},{CY - 56}" fill="none" stroke="{COR["out"]}" stroke-width="2.4" marker-start="url(#p{COR["out"][1:]})"/>')
    s.append(texto(CX, CY - 72, 'ω', 19, 'bold', 'middle', COR['out']))
    s.append(legenda(45, 855, [('ok', 'caixa', 'etapa do comando'), ('pot', 'caixa', 'potência'),
                               ('cinza', 'trac', 'estimativa sem encoder')], passo=50))
    s.append('</svg>')
    salva(OUT, 'fw_cinematica', ''.join(s))


alimentacao()
sensores()
ciclo()
cinematica()
print('ok')
