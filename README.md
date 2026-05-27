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

### Componente principale

* **Controler:** Raspberry Pi Pico 2W
* **Senzori:** Senzor umiditate sol (FC-28), Senzor nivel apă 
* **Actuatori:** Mini pompă de apă submersibilă (3–5V DC), Modul driver 5A cu MOFSET IRF520
* **Interfață:** Display LCD1602 (cu modul I2C PCF8574), Buton selecție tip plantă
* **Accesorii:** Tub silicon, rezervor apă

### Schematic
![Schematic](docs/schematic1.png)

### Funcționare sistem: schema bloc

![Schema bloc](docs/bloc.png)

### Sistemul operează continuu urmând un ciclu de automatizare în 7 pași:

1. **Senzorul de umiditate** măsoară nivelul solului.
2. **Pico** procesează datele și decide acțiunea.
3. Dacă solul este uscat, **Pico** trimite PWM la driverul MOSFET.
4. **Driverul** activează pompa de apă.
5. **Apa** este transportată către plantă.
6. **LCD** afișează informații în timp real.
7. **Utilizatorul** poate schimba planta din buton.
<br>

### Alimentare

* **Sursa de 3.3V** alimentează Pico, LCD, driver, **sursa de 5V** pentru pompa de apă
* **GND comun** pentru toate modulele.

### Modul de funcționare a modulului driver 5A cu MOFSET IRF520
![Modul de funcționare Modul driver 5A cu MOFSET IRF520](docs/mosfet.png)
<br>

### Alocarea pinilor GPIO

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

### Legendă

| Element                       | Rol / Scop                   | De ce este necesar?                                                                                                                    |
|:------------------------------|:-----------------------------|:---------------------------------------------------------------------------------------------------------------------------------------|
| **Raspberry Pi Pico 2W**      | **Controler central**        | Reprezintă creierul sistemului. Procesează semnalele de la senzor și buton, execută logica de udare și comandă afișajul și pompa.      |
| **Sursă de alimentare**       | **Sursă energie**            | Furnizează tensiunea necesară funcționării microcontrollerului și a actuatorilor (pompă/releu).                                        |
| **Senzor umiditate sol**      | **Input analogic (ADC)**     | Monitorizează constant cât de uscat este solul. Fără el, sistemul nu ar ști când trebuie să pornească irigarea.                        |
| **LCD 1602 (I2C)**            | **Interfață vizuală**        | Oferă feedback în timp real utilizatorului (procent umiditate, tip plantă selectat), facilitând monitorizarea fără PC.                 |
| **Selector plante (Buton)**   | **Input digital (GPIO)**     | Permite utilizatorului să schimbe profilul de udare (ex: de la Cactus la Flori). Este necesar pentru versatilitatea sistemului.        |
| **Modul driver 5A cu MOFSET IRF520**     | **Comutator electromecanic** | Acționează ca un întrerupător controlat digital. Este vital pentru a izola circuitul sensibil al Pico-ului de consumul mare al pompei. |
| **Pompă de apă**              | **Actuator principal**       | Execută acțiunea fizică de transport al apei din rezervor către plantă.                                                                |
| **Rezervor de apă**           | **Stocare apă**              | Reprezintă sursa de apă a sistemului, asigurând autonomia dispozitivului.                                                              |
| **Planta (Aloe/Cactus etc.)** | **Destinația finală**        | Elementul beneficiar al sistemului, a cărui stare dictează parametrii de configurare ai software-ului.                                 |

<br>

### Module funcționale

1. **Modulul de afișare** este realizat cu ajutorul unui display LCD, utilizat pentru prezentarea informațiilor către utilizator, precum umiditatea solului, starea sistemului și tipul plantei. Acesta funcționează la 3.3V și este conectat direct pentru adaptarea semnalelor.

2. **Modulul de control** este reprezentat de microcontrollerul **Raspberry Pi Pico 2W**, care preia datele de la senzor, le procesează și decide dacă trebuie activată pompa. De asemenea, acesta controlează afișajul și poate prelua comenzi de la utilizator.

3. **Modulul de comandă** a pompei utilizează un releur, permițând controlul unui consumator de putere mai mare și protejând microcontrollerul. Pompa este responsabilă pentru transportul apei din rezervor către plantă, fiind activată doar atunci când este necesar.

4. **Modulul de măsurare** este realizat cu ajutorul senzorului de umiditate, care transmite valori analogice sau digitale către microcontroller. Aceste valori sunt comparate cu praguri prestabilite pentru a determina necesitatea udării.

5. **Modulul de irigare** include pompa, rezervorul și tuburile, asigurând distribuția apei către plantă. Sistemul include și un mecanism de identificare a plantei (manual), care permite ajustarea parametrilor de udare.

6. **Modulul de alimentare** furnizează energia necesară întregului sistem, fiind necesară o separare între partea de control (3.3V) și cea de putere (pompa). Condensatoarele sunt utilizate pentru stabilizarea tensiunii și reducerea zgomotului electric.


## 5. Documente foto și video

![](docs/poza1.jpeg)
![](docs/poza2.jpeg)
![](docs/poza3.jpeg)
![](docs/poza4.jpeg)
[Vezi demo video](docs/demo (1).mp4)
