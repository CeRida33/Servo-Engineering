clear; clc; close all;

%---------------------- Settings ---------------------------
DEMO     = false;    % true = example data, no Arduino needed
PORT     = "COM4";   % Arduino IDE: Tools > Port (close Serial Monitor first)
DURATION = 60;       % Logging time [s]

%---------------------- Get data ---------------------------
if DEMO
    [t_elev, pos_elev, requests, t_door, door_pct] = example_data();
else
    [t_elev, pos_elev, requests, t_door, door_pct] = read_arduino(PORT, DURATION);
end

%---------------------- Plot -------------------------------
plot_elevator(t_elev, pos_elev, requests, t_door, door_pct);


%---------------------- Functions --------------------------

function [t_elev, pos_elev, requests, t_door, door_pct] = read_arduino(port, duration)
% Reads "t_ms,kind,value" lines from Plotting.ino and saves them to Excel.
% kind: P = encoder count, O = door position (both 50 Hz), F = reached floor,
%       U = hall call up, D = hall call down, C = cabin request.
    COUNTS_PER_FLOOR = 8384;        % Same as in the Arduino code
    DOOR_HALF_STEPS  = 200;         % Same as in the Arduino code

    s = serialport(port, 115200);   % Opening the port resets the Arduino
    s.Timeout = 1;

    % Wait for the header printed in setup()
    while true
        line = readline(s);
        if ~isempty(line) && startsWith(strtrim(line), "t_ms"), break; end
    end

    t = []; kind = strings(0); val = [];
    tic
    while toc < duration
        line = readline(s);
        if isempty(line), continue; end
        parts = split(strtrim(line), ",");
        if numel(parts) ~= 3, continue; end
        t(end+1)    = str2double(parts(1)) / 1000;  %#ok<AGROW>
        kind(end+1) = parts(2);                     %#ok<AGROW>
        val(end+1)  = str2double(parts(3));         %#ok<AGROW>
    end
    clear s

    % Save raw log for Excel
    writetable(table(t', kind', val', 'VariableNames', ["t_s", "kind", "value"]), ...
               "elevator_log.xlsx");

    % Elevator position from the encoder, in floors (1 = floor 1)
    isP = kind == "P";
    t_elev   = t(isP);
    pos_elev = val(isP) / COUNTS_PER_FLOOR + 1;

    % Door opening in percent (0 = closed, 100 = open)
    isO = kind == "O";
    t_door   = t(isO);
    door_pct = val(isO) / DOOR_HALF_STEPS * 100;

    % Requests with the time they were pressed
    names = dictionary(["U", "D", "C"], ["up", "down", "cabin"]);
    r = ismember(kind, ["U", "D", "C"]);
    requests = table(t(r)', val(r)', names(kind(r))', ...
                     'VariableNames', ["t", "floor", "type"]);
end


function [t_elev, pos_elev, requests, t_door, door_pct] = example_data()
% Realistic run with smooth ramps: cabin call to 4, up call at 2,
% down call at 6, cabin call to 1. The door opens at every stop.
    t_elev = 0:0.02:32;
    key_t   = [0 2.5 6 11 14 19 23.5 28 30 32];
    key_pos = [1 1   4 4  6  6  2    2  1  1 ];
    pos_elev = interp1(key_t, key_pos, t_elev, "pchip");

    t_door = t_elev;
    key_t   = [0 6.1 6.7 10.3 10.9 14.1 14.7 18.3 18.9 23.6 24.2 27.3 27.9 30.1 30.7 32];
    key_pct = [0 0   100 100  0    0    100  100  0    0    100  100  0    0    100  100];
    door_pct = interp1(key_t, key_pct, t_door, "pchip");

    requests = table([2.0; 6.0; 7.5; 23.0], [4; 2; 6; 1], ...
                     ["cabin"; "up"; "down"; "cabin"], ...
                     'VariableNames', ["t", "floor", "type"]);
end


function plot_elevator(t_elev, pos_elev, requests, t_door, door_pct)
% Top: elevator position with colour-coded requests. Bottom: door opening.
    green = [0 0.6 0];
    red   = [0.85 0.1 0.1];
    blue  = [0.2941 0.6118 0.8275];

    f = figure();
    f.Position = [100, 100, 800, 900];
    theme(f, "light")   % White background for the report, also in dark mode
    tl = tiledlayout(3, 1, "TileSpacing", "compact");

    %---- Elevator (top, 2/3 of the height) ----
    ax1 = nexttile(tl, [2 1]);
    hold on

    % Elevator position from the encoder
    h(1) = plot(t_elev, pos_elev, "Color", [0 0 0], "LineWidth", 2);

    % Requests, drawn after the line so they lie on top
    sel = @(type) requests(requests.type == type, :);
    up = sel("up"); down = sel("down"); cab = sel("cabin");
    h(2) = scatter(up.t,   up.floor,   150, green, "filled");
    h(3) = scatter(down.t, down.floor, 150, red,   "filled");
    h(4) = scatter(cab.t,  cab.floor,  150, blue,  "filled");

    grid on
    set(ax1, "GridAlpha", 0.3, "FontName", "Times New Roman", "XTickLabel", [])
    ylim([0.5, 7.5])
    yticks(1:7)
    ylabel("Floor", 'FontName', 'Times New Roman')
    legend(h, "Elevator", "Request up", "Request down", "Cabin request", ...
           "Location", "best", 'FontName', 'Times New Roman')

    %---- Door (bottom) ----
    ax2 = nexttile(tl);
    plot(t_door, door_pct, "Color", [0 0 0], "LineWidth", 2)

    grid on
    set(ax2, "GridAlpha", 0.3, "FontName", "Times New Roman")
    ylim([-10, 110])
    yticks([0 100])
    yticklabels(["Closed", "Open"])
    ylabel("Door", 'FontName', 'Times New Roman')
    xlabel("Time [s]", 'FontName', 'Times New Roman')

    % Same time axis for both plots
    linkaxes([ax1, ax2], "x")
    xlim(ax1, [0, t_elev(end)])
    fontsize(f, 30, "points")
end
