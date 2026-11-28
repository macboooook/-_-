def update():
    global offset_x, offset_y

    ax = wiimote[0].acceleration.x
    ay = wiimote[0].acceleration.y

    # Home 버튼: 현재 잡은 자세를 0점(기준)으로 보정
    if wiimote[0].buttons.button_down(WiimoteButtons.Home):
        offset_x = ax
        offset_y = ay

    # 1 버튼: 보정 초기화
    if wiimote[0].buttons.button_down(WiimoteButtons.One):
        offset_x = 0.0
        offset_y = 0.0

    if wiimote[0].buttons.button_down(WiimoteButtons.B):
        mx = filters.deadband(ax - offset_x, 1.2)
        my = filters.deadband(ay - offset_y, 1.2)
        mouse.deltaX = mx * 1.8
        mouse.deltaY = my * 1.8

    mouse.leftButton = wiimote[0].buttons.button_down(WiimoteButtons.A)
    mouse.rightButton = wiimote[0].buttons.button_down(WiimoteButtons.Plus)

    if wiimote[0].buttons.button_down(WiimoteButtons.DPadUp):
        mouse.wheel = 20
    elif wiimote[0].buttons.button_down(WiimoteButtons.DPadDown):
        mouse.wheel = -20

if starting:
    offset_x = 0.0
    offset_y = 0.0
    system.setThreadTiming(TimingTypes.HighresSystemTimer)
    system.threadExecutionInterval = 10
    wiimote[0].acceleration.update += update
