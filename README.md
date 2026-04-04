# WinxClubSM

# Dispozitiv de udare a plantelor

Proiect Sisteme cu Microprocesoare

<br>

## 1. Descriere generală

Proiectul constă în realizarea unui sistem automat de irigație bazat pe o placă **Raspberry Pi Pico 2W**, care
monitorizează umiditatea solului și udă plantele în mod automat. Sistemul afișează informații relevante pe un display și
adaptează frecvența udării în funcție de tipul plantei setectate.

## Scopul sistemului

- Monitorizarea nivelului de umiditate al solului
- Udarea automată a plantelor atunci când este necesar
- Afișarea datelor pe un display
- Adaptarea udării în funcție de tipul plantei (ex: cactus, aloe, flori)

<br>

## 2. Cerințe funcționale

### Monitorizare

- Măsurarea periodică a umidității solului
- Procesarea datelor de la senzor

### Decizie de irigare

- Compararea umidității cu un prag prestabilit
- Determinarea necesității udării

### Control irigare

- Activarea pompei pentru udare
- Oprirea pompei la atingerea nivelului optim sau după un timp prestabilit

### Afișare date

- Nivelul umidității (%)
- Starea sistemului (udare / standby)

### Identificare plantă

- Detectarea tipului de plantă (ex: cactus, aloe)
- Selectarea automată a parametrilor de udare:
    - prag de umiditate
    - frecvență udare

### Management apă

- Utilizarea unui rezervor de apă

<br>

## 3. Cerințe non-funcționale

### Performanță

- Răspuns în timp real (maxim câteva secunde)
- Citiri stabile și precise

### Fiabilitate

- Funcționare continuă fără erori
- Protecție pentru pompă (fără funcționare fără apă)

### Scalabilitate

- Posibilitatea extinderii cu mai mulți senzori / plante

### Consum energetic

- Consum redus de energie

### Ușurință în utilizare

- Interfață simplă pe display
- Configurare ușoară a tipului de plantă

### Siguranță

- Izolare electrică între pompă și microcontroller
- Protecție la scurtcircuit și supratensiune

### Mentenanță

- Curățare și reumplere ușoară a rezervorului
- Componente ușor de înlocuit

## Exemple de logică de udare

| Plantă | Umiditate minimă | Frecvență udare |
|--------|------------------|-----------------|
| Cactus | 20–30%           | rar             |
| Aloe   | 30–40%           | moderat         |
| Flori  | 40–60%           | frecvent        |

<br>

## 4. Definire arhitectură sistem

### Componente Principale

* **Controler:** Raspberry Pi Pico 2W
* **Senzori:** Senzor umiditate sol (FC-28), Senzor nivel apă (opțional)
* **Actuatori:** Mini pompă de apă submersibilă (3–5V DC), Modul releu JQC-3FF-S-Z
* **Interfață:** Display LCD1602 (cu modul I2C PCF8574), Buton selecție tip plantă
* **Accesorii:** Diodă flyback 1N4007, Condensator 100 µF (stabilizare), tuburi silicon, rezervor apă

<br>

### Alocarea Pinilor GPIO

| Pin Fizic  | Port (GP) | Conectat la     | Direcție | Funcție                       |
|:-----------|:----------|:----------------|:---------|:------------------------------|
| **Pin 6**  | **GP4**   | LCD1602 SDA     | Ieșire   | Date I2C0                     |
| **Pin 7**  | **GP5**   | LCD1602 SCL     | Ieșire   | Ceas I2C0                     |
| **Pin 19** | **GP14**  | Buton           | Intrare  | Selecție tip plantă (Pull-up) |
| **Pin 20** | **GP15**  | Releu IN        | Ieșire   | Control pompă (Active LOW)    |
| **Pin 31** | **GP26**  | Senzor FC-28    | Intrare  | ADC0 (Măsurare umiditate)     |
| **Pin 40** | **VBUS**  | Releu/Pompă/LCD | Putere   | Alimentare 5V (USB)           |
| **Pin 36** | **3V3**   | Senzor FC-28    | Putere   | Tensiune referință 3.3V       |
| **Pin 38** | **GND**   | Toate modulele  | Masă     | Ground comun                  |

Sistemul utilizează o arhitectură de tip **hub-and-spoke**, unde Raspberry Pi Pico 2W gestionează toate fluxurile de
date și comenzi.

### Diagrama arhitecturii

![Arhitectura sistemului de irigare](docs/Arhitectura_sistemului_de_irigare.jpg)

### Module Funcționale

1. **Modulul de afișare** este realizat cu ajutorul unui display LCD, utilizat pentru prezentarea informațiilor către utilizator, precum umiditatea solului, starea sistemului și tipul plantei. Acesta funcționează la 3.3V și este conectat direct pentru adaptarea semnalelor.

2. **Modulul de control** este reprezentat de microcontrollerul **Raspberry Pi Pico 2W**, care preia datele de la senzor, le procesează și decide dacă trebuie activată pompa. De asemenea, acesta controlează afișajul și poate prelua comenzi de la utilizator.

3. **Modulul de comandă** a pompei utilizează un releur, permițând controlul unui consumator de putere mai mare și protejând microcontrollerul. Pompa este responsabilă pentru transportul apei din rezervor către plantă, fiind activată doar atunci când este necesar.

4. **Modulul de măsurare** este realizat cu ajutorul senzorului de umiditate, care transmite valori analogice sau digitale către microcontroller. Aceste valori sunt comparate cu praguri prestabilite pentru a determina necesitatea udării.

5. **Modulul de irigare** include pompa, rezervorul și tuburile, asigurând distribuția apei către plantă. Sistemul include și un mecanism de identificare a plantei (manual), care permite ajustarea parametrilor de udare.

6. **Modulul de alimentare** furnizează energia necesară întregului sistem, fiind necesară o separare între partea de control (3.3V) și cea de putere (pompa). Condensatoarele sunt utilizate pentru stabilizarea tensiunii și reducerea zgomotului electric.
