# Mapas conceituais da versão atualizada (24/11/2026), em esqueleto do Excalidraw: caixas com posição e tamanho, setas com os pontos e os rótulos.
# Uso: python mapas.py PASTA_DE_SAIDA (grava mapa_mecanico.json, mapa_eletrico.json, mapa_software.json e mapa_geral.json)
import json, sys
COR = {'mec': ('#e03131', '#ffc9c9'), 'ele': ('#f08c00', '#ffec99'), 'sw': ('#1971c2', '#a5d8ff'), 'int': ('#2f9e44', '#b2f2bb')}
class Mapa:
    def __init__(s, dom): s.el = []; s.n = {}; s.dom = dom
    def no(s, i, x, y, w, h, txt, tipo='n', dom=None, fs=16):
        st, bg = COR[dom or s.dom]
        r = {'type': 'rectangle', 'id': i, 'x': x, 'y': y, 'width': w, 'height': h, 'roundness': {'type': 3},
             'strokeColor': st, 'backgroundColor': 'transparent', 'fillStyle': 'solid', 'strokeWidth': 2, 'roughness': 1}
        cor = st
        if tipo == 'raiz': r.update(strokeColor='#1e1e1e', backgroundColor='#e9ecef'); cor = '#1e1e1e'
        elif tipo == 'sub': r.update(backgroundColor=bg)
        elif tipo == 'trac': r.update(strokeColor='#343a40', strokeStyle='dashed'); cor = '#343a40'
        r['label'] = {'text': txt, 'fontSize': fs, 'strokeColor': cor, 'fontFamily': 5}
        s.el.append(r); s.n[i] = (x, y, w, h)
    def pt(s, i, lado, f=0.5):
        x, y, w, h = s.n[i]
        return {'t': (x + w * f, y), 'b': (x + w * f, y + h), 'l': (x, y + h * f), 'r': (x + w, y + h * f)}[lado]
    def seta(s, a, la, b, lb, txt=None, via=(), dom=None, trac=False, fa=0.5, fb=0.5, cab=True, rot=None):
        st = '#343a40' if trac else COR[dom or s.dom][0]
        p = [s.pt(a, la, fa)] + list(via) + [s.pt(b, lb, fb)]
        x0, y0 = p[0]
        e = {'type': 'arrow', 'x': x0, 'y': y0, 'points': [[px - x0, py - y0] for px, py in p], 'strokeColor': st,
             'strokeWidth': 2 if not trac else 1, 'roughness': 1, 'endArrowhead': 'arrow' if cab else None, 'startArrowhead': None}
        if trac: e['strokeStyle'] = 'dashed'
        if txt and not rot: e['label'] = {'text': txt, 'fontSize': 13, 'strokeColor': st, 'fontFamily': 5}
        s.el.append(e)
        if txt and rot:
            s.el.append({'type': 'text', 'x': rot[0], 'y': rot[1], 'text': txt, 'fontSize': 13, 'strokeColor': st, 'fontFamily': 5})
    def titulo(s, x, y, txt):
        s.el.append({'type': 'text', 'x': x, 'y': y, 'text': txt, 'fontSize': 24, 'strokeColor': '#1e1e1e', 'fontFamily': 5})
    def desloca(s, dx, dy):
        out = []
        for e in s.el:
            e = json.loads(json.dumps(e)); e['x'] += dx; e['y'] += dy
            if 'id' in e: e['id'] = e['id'] + '_%d' % dx
            out.append(e)
        return out

# ---------------- Mapa 1: mecânica ----------------
m = Mapa('mec'); W = 180; H = 64
m.titulo(400, 0, 'Mapa Conceitual 1 - Mecânica')
m.no('raiz', 450, 60, 230, H, 'Robô de Sumô\n(Sistema Autônomo)', 'raiz')
m.no('sub', 470, 180, 190, H, 'Subsistema\nMecânico', 'sub')
m.seta('raiz', 'b', 'sub', 't', 'composto de')
m.no('sup', 20, 320, W, H, 'Estrutura de\nsuporte'); m.no('loc', 475, 320, W, H, 'Estrutura de\nlocomoção'); m.no('ata', 960, 320, W, H, 'Estrutura de\nataque')
m.seta('sub', 'b', 'sup', 't', 'dividido em', fa=0.3); m.seta('sub', 'b', 'loc', 't'); m.seta('sub', 'b', 'ata', 't', 'dividido em', fa=0.7)
m.no('chassi', 10, 450, 200, H, 'Chassi LAB3-B, em\nPLA, de dois andares')
m.seta('sup', 'b', 'chassi', 't', 'é')
filhos = [('ss', 'Suportes dos\nsensores (7)', 580, 'tr1', 'VL53L0X x7', 'fixam os'),
          ('tampa', 'Tampas sobre\nas baterias', 700, 'tr2', 'Bateria 3S e\ncélula 18650', 'sustentam a'),
          ('prat', 'Prateleira da\neletrônica', 820, 'tr3', 'ESP32 e placa\nextensora', 'abriga o'),
          ('base', 'Base, no andar\nde baixo', 940, 'tr4', 'Driver HW-956\ne TCRT5000 x4', 'fixa o')]
for k, (i, t, y, ti, tt, lab) in enumerate(filhos):
    m.no(i, 30, y, W, H, t); m.no(ti, 260, y, 175, H, tt, 'trac', fs=15)
    m.seta('chassi', 'l', i, 'l', 'contém' if k == 0 else None, via=[(0, 482), (0, y + H / 2)], fa=0.5, rot=(-52, 530))
    m.seta(i, 'r', ti, 'l', lab, trac=True)
m.no('cx', 475, 450, W, H, 'Caixas de redução\n(x2)'); m.seta('loc', 'b', 'cx', 't', 'composta de')
m.no('mot', 740, 450, 160, H, '2 Motores\nJGB37-520', 'trac', fs=15); m.seta('mot', 'l', 'cx', 'r', 'acionam as', trac=True)
m.no('eixo', 475, 580, W, H, 'Eixos e\nacopladores (x2)'); m.seta('cx', 'b', 'eixo', 't', 'transmitem torque por')
m.no('roda', 465, 710, 200, H, 'StickyMAX S20 de\n32 mm (x2)'); m.seta('eixo', 'b', 'roda', 't', 'que giram as')
m.no('rampa', 945, 450, 210, H, 'Rampa frontal (ponta\na 3 mm do chão)'); m.seta('ata', 'b', 'rampa', 't', 'composta de')
m.no('placas', 955, 580, 190, H, 'Placas da rampa\nem V (x2)'); m.seta('ata', 'r', 'placas', 'r', None, via=[(1190, 352), (1190, 612)])
m.no('ir', 955, 710, 190, H, 'Desviam sensores\nIR do oponente'); m.seta('placas', 'b', 'ir', 't', 'que')
MEC = m

# ---------------- Mapa 2: elétrico ----------------
e = Mapa('ele')
e.titulo(420, 0, 'Mapa Conceitual 2 - Projeto Elétrico/Eletrônico')
e.no('raiz', 590, 60, 200, 56, 'Robô de Sumô 1 kg', 'raiz')
e.no('sub', 590, 170, 200, H, 'Projeto Elétrico/\nEletrônico', 'sub'); e.seta('raiz', 'b', 'sub', 't', 'é composto de')
e.no('ali', 190, 300, W, 56, 'Alimentação'); e.no('pro', 560, 300, W, 56, 'Processamento'); e.no('aci', 980, 300, W, 56, 'Acionamento'); e.no('sen', 1370, 300, W, 56, 'Sensoriamento')
e.seta('sub', 'b', 'ali', 't', 'dividido em', fa=0.2); e.seta('sub', 'b', 'pro', 't', fa=0.4); e.seta('sub', 'b', 'aci', 't', fa=0.6); e.seta('sub', 'b', 'sen', 't', 'dividido em', fa=0.8)
e.no('b3s', 190, 420, W, H, 'Bateria 3S\n(3 células LG 3200)'); e.seta('ali', 'b', 'b3s', 't', 'feita por')
e.no('bms', 190, 550, W, 56, 'BMS 3S 20 A'); e.seta('b3s', 'b', 'bms', 't', 'protegida por')
e.no('c18', -60, 420, 170, H, 'Célula 18650\nda lógica'); e.seta('ali', 'l', 'c18', 't', 'feita por', via=[(25, 328)], rot=(40, 305))
e.no('shd', -70, 550, 190, H, 'Módulo 18650\nBattery Shield V3'); e.seta('c18', 'b', 'shd', 't', 'encaixada no')
e.no('usb', -70, 680, 190, H, 'Chave liga/desliga\ne carga micro-USB'); e.seta('shd', 'b', 'usb', 't', 'com')
e.no('esp', 530, 420, 240, H, 'ESP32-WROOM-32D\nna placa extensora'); e.seta('pro', 'b', 'esp', 't', 'feito pelo')
e.seta('shd', 'r', 'esp', 'l', '5 V por cabo USB\n(USB-C da extensora)', via=[(150, 582), (150, 760), (490, 760), (490, 452)], rot=(300, 716))
e.no('bot', 540, 560, 140, 56, 'Botão de início'); e.seta('bot', 't', 'esp', 'b', 'inicia o', fb=0.25)
e.no('dip', 745, 560, 140, 56, 'Chave DIP\n4 vias'); e.seta('dip', 't', 'esp', 'b', 'escolhe a\nestratégia', fb=0.93)
e.no('drv', 960, 420, 220, H, 'Driver ponte H HW-956\n3-18 V / 10 A'); e.seta('aci', 'b', 'drv', 't', 'composto de')
e.seta('esp', 'r', 'drv', 'l', 'PWM 1 kHz e sentido', fa=0.3, fb=0.3)
e.seta('bms', 'b', 'drv', 'l', 'alimenta (12 V)', via=[(280, 650), (920, 650), (920, 471)], fb=0.8, rot=(300, 628))
e.no('mot', 970, 560, 200, H, '2 Motores JGB37-520\n12 V / 319 rpm'); e.seta('drv', 'b', 'mot', 't', 'aciona os')
e.no('vl', 1250, 420, 190, H, 'VL53L0X x7\n(ToF, I2C)'); e.no('tc', 1490, 420, 190, H, 'TCRT5000 x4\n(saída A0)')
e.seta('sen', 'b', 'vl', 't', 'composto de', fa=0.3); e.seta('sen', 'b', 'tc', 't', fa=0.7)
e.no('op', 1265, 550, 160, 56, 'Oponente'); e.seta('vl', 'b', 'op', 't', 'detecta o')
e.no('xs', 1205, 670, 280, H, '1 XSHUT por sensor: 3 na\nfrente, 2 nos lados, 2 atrás'); e.seta('op', 'b', 'xs', 't', 'com', )
e.no('bd', 1490, 550, 190, H, 'Borda do dojô\n(leitura analógica)'); e.seta('tc', 'b', 'bd', 't', 'detecta a')
e.seta('xs', 'b', 'esp', 'b', 'enviam leituras ao', via=[(1345, 800), (712, 800)], trac=True, fb=(712 - 530) / 240, rot=(900, 806))
e.seta('bd', 'b', 'esp', 'b', None, via=[(1585, 800), (712, 800)], trac=True, fb=(712 - 530) / 240)
e.no('gnd', 190, 790, 190, 56, 'GND comum a\ntodos os circuitos', 'trac', fs=15)
ELE = e

# ---------------- Mapa 3: software ----------------
w = Mapa('sw'); CW = 290
w.titulo(560, 0, 'Mapa Conceitual 3 - Projeto de Software')
w.no('raiz', 640, 60, 200, 56, 'Robô de Sumô 1 kg', 'raiz')
w.no('sub', 630, 170, 220, H, 'Projeto de Software', 'sub'); w.seta('raiz', 'b', 'sub', 't', 'é composto de')
cols = [('ini', 'Inicialização e partida'), ('per', 'Sensoriamento e percepção'), ('dec', 'Decisão e estados'), ('est', 'Estratégias de combate'), ('aci', 'Acionamento e execução')]
X = [0, 330, 660, 990, 1400]
for k, (i, t) in enumerate(cols):
    w.no(i, X[k], 310, CW, 56, t)
    w.seta('sub', 'b', i, 't', 'organiza-se em' if k == 2 else None, fa=0.1 + 0.2 * k)
def cadeia(col, x, itens, y0=430, dy=125, h=64):
    ant = col
    for i, (nid, txt, lab) in enumerate(itens):
        w.no(nid, x, y0 + dy * i, CW, h, txt, fs=15)
        w.seta(ant, 'b', nid, 't', lab); ant = nid
cadeia('ini', 0, [('cfg', 'Configuração de GPIO, ADC,\nI2C e saídas PWM', 'configura'),
                  ('dip', 'Chave DIP: Rush, Flank ou\nFan out; via 4: rastreio', 'lê a'),
                  ('bot', 'Botão de início com espera\ninicial de 5 segundos', 'aguarda o'),
                  ('wifi', 'Wi-Fi só fora da luta: painel,\ncalibração e gravação', 'no aperto, desliga o')])
cadeia('per', 330, [('tof', 'Leitura das distâncias via\nI2C (sete VL53L0X)', 'realiza a'),
                    ('bay', 'Rastreador bayesiano:\nposição do oponente', 'combina as leituras no')])
w.no('adc', 330, 690, CW, H, 'Leitura dos sinais de\nborda via ADC', fs=15)
w.seta('per', 'l', 'adc', 'l', 'realiza também a', via=[(315, 338), (315, 722)], rot=(222, 600))
w.no('lim', 330, 815, CW, H, 'Limiares calibrados no dojô\nidentificam o lado da borda', fs=15); w.seta('adc', 'b', 'lim', 't', 'interpreta por')
w.no('loc', 330, 940, CW, H, 'Localização no dojô\npela cinemática e pela borda', fs=15); w.seta('lim', 'b', 'loc', 't', 'alimenta a')
cadeia('dec', 660, [('seq', 'Espera → contagem → busca →\nmira ou rastreio → ataque', 'organiza o\ncomportamento em'),
                    ('tra', 'Transições por sensores e\ntemporizadores (AFD)', 'muda de estado por'),
                    ('fug', 'Fuga da borda com\nprioridade sobre tudo', 'dá à borda')])
itens = [('rush', 'Rush: achar o oponente na\nfrente, alinhar e ir reto', 'incluem'),
         ('flank', 'Flank: curva até a linha,\ngiro para dentro e ataque', 'incluem'),
         ('fan', 'Fan out: zigue-zague que\nsegue o oponente até 15 cm', 'incluem'),
         ('ras', 'Rastreio (via 4): giro parado\naté o rumo do oponente travar', 'podem usar o'),
         ('per2', 'Oponente perdido:\nretomar a busca', 'preveem'),
         ('esc', 'Escape da borda comum\nàs três estratégias', 'compartilham')]
for k, (i, t, lab) in enumerate(itens):
    y = 430 + 105 * k
    w.no(i, 1080, y, 270, H, t, fs=15)
    w.seta('est', 'l', i, 'l', lab if lab != (itens[k - 1][2] if k else None) else None, via=[(1000, 338), (1000, y + H / 2)], rot=(1008, y + H / 2 - 20))
cadeia('aci', 1400, [('cmd', 'Comandos independentes para\nmotor esquerdo e direito', 'produz'),
                     ('pwm', 'PWM de 1 kHz e sentido para\nos dois canais da ponte H', 'convertidos em'),
                     ('esc2', 'Escrita nas entradas\nIN1 a IN4', 'aplicados pela'),
                     ('ciclo', 'Ciclo sem espera bloqueante:\nsensores no núcleo 0,\ndecisão no núcleo 1', 'atualizada por')])
w.no('int', 700, 1090, CW, H, 'Integrações com os projetos\nelétrico e mecânico', 'sub', dom='int')
grupos = [('i1', 'Sensores ↔ software', 'relacionam montagem e leitura',
           'Posição e orientação dos sensores\ndefinem os setores de detecção.\nCalibrar a borda e os ToF no dojô.'),
          ('i2', 'ESP32 / ponte H ↔ software', 'ligam entradas e saídas',
           'ESP32 executa a lógica de controle.\nPonte H recebe PWM e sentido.\nChave DIP define estratégia e rastreio.'),
          ('i3', 'Rodas / lâmina ↔ software', 'relacionam movimento e ataque',
           'Ajustar PWM e tempo de manobra\nà tração, às rodas e à geometria.\nAlinhar a lâmina antes de empurrar.')]
for k, (i, t, lab, folha) in enumerate(grupos):
    x = 80 + 560 * k
    w.no(i, x, 1240, 420, 56, t, dom='int')
    w.seta('int', 'b', i, 't', lab, dom='int', fa=0.2 + 0.3 * k)
    w.no(i + 'f', x, 1370, 420, 90, folha, dom='int', fs=15)
    w.seta(i, 'b', i + 'f', 't', 'exigem que o projeto considere', dom='int')
SW = w

out = sys.argv[1]
json.dump(MEC.el, open(out + '/mapa_mecanico.json', 'w'), ensure_ascii=False)
json.dump(ELE.el, open(out + '/mapa_eletrico.json', 'w'), ensure_ascii=False)
json.dump(SW.el, open(out + '/mapa_software.json', 'w'), ensure_ascii=False)
geral = MEC.desloca(0, 0) + ELE.desloca(1330, 0) + SW.desloca(1330 + 1820, 0)
json.dump(geral, open(out + '/mapa_geral.json', 'w'), ensure_ascii=False)
print('ok', len(MEC.el), len(ELE.el), len(SW.el))
