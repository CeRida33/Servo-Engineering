clear; clc; close all;

%---------------------- Settings ---------------------------
DEMO     = false;    % true = example data, no Arduino needed
PORT     = "COM3";   % Arduino IDE: Tools > Port (close Serial Monitor first)
DURATION = 60;       % Logging time [s]

%---------------------- Get data ---------------------------
if DEMO
    [t_elev, floor_elev, requests] = example_data();
else
    [t_elev, floor_elev, requests] = read_arduino(PORT, DURATION);
end

%---------------------- Plot -------------------------------
plot_elevator(t_elev, floor_elev, requests);


%---------------------- Functions --------------------------

function [t_elev, floor_elev, requests] = read_arduino(port, duration)
% Reads "t_ms,kind,floor" lines from Plotting.ino and saves them to Excel.
% kind: F = reached floor, U = hall call up, D = hall call down, C = cabin.
    s = serialport(port, 115200);   % Opening the port resets the Arduino
    s.Timeout = 1;

    % Wait for the header printed in setup()
    while true
        line = readline(s);
        if ~isempty(line) && startsWith(strtrim(line), "t_ms"), break; end
    end

    t = []; kind = strings(0); fl = [];
    tic
    while toc < duration
        line = readline(s);
        if isempty(line), continue; end
        parts = split(strtrim(line), ",");
        if numel(parts) ~= 3, continue; end
        t(end+1)    = str2double(parts(1)) / 1000;  %#ok<AGROW>
        kind(end+1) = parts(2);                     %#ok<AGROW>
        fl(end+1)   = str2double(parts(3));         %#ok<AGROW>
    end
    clear s

    % Save raw log for Excel
    writetable(table(t', kind', fl', 'VariableNames', ["t_s", "kind", "floor"]), ...
               "elevator_log.xlsx");

    % Elevator line: arrivals, held until the end of the log
    isF = kind == "F";
    t_elev     = [t(isF), duration];
    floor_elev = [fl(isF), fl(find(isF, 1, "last"))];

    % Requests with the time they were pressed
    names = dictionary(["U", "D", "C"], ["up", "down", "cabin"]);
    r = ~isF;
    requests = table(t(r)', fl(r)', names(kind(r))', ...
                     'VariableNames', ["t", "floor", "type"]);
end


function [t_elev, floor_elev, requests] = example_data()
% Realistic run: cabin call to 4, up call at 2, down call at 6, cabin call to 1.
    t_elev     = [0 3.1 4.2 5.3 11.1 12.2 18.1 19.2 20.3 21.4 27.6 32];
    floor_elev = [1 2   3   4   5    6    5    4    3    2    1    1 ];
    requests = table([2.0; 6.0; 7.5; 23.0], [4; 2; 6; 1], ...
                     ["cabin"; "up"; "down"; "cabin"], ...
                     'VariableNames', ["t", "floor", "type"]);
end


function plot_elevator(t_elev, floor_elev, requests)
% Step plot of the elevator floor with colour-coded requests on top.
    green = [0 0.6 0];
    red   = [0.85 0.1 0.1];
    blue  = [0.2941 0.6118 0.8275];

    f = figure();
    f.Position = [100, 100, 800, 600];
    theme(f, "light")   % White background for the report, also in dark mode
    hold on

    % Elevator position (stairs = step with where="post")
    h(1) = stairs(t_elev, floor_elev, "Color", [0 0 0], "LineWidth", 2);

    % Requests, drawn after the line so they lie on top
    sel = @(type) requests(requests.type == type, :);
    up = sel("up"); down = sel("down"); cab = sel("cabin");
    h(2) = scatter(up.t,   up.floor,   150, green, "filled");
    h(3) = scatter(down.t, down.floor, 150, red,   "filled");
    h(4) = scatter(cab.t,  cab.floor,  150, blue,  "filled");

    grid on
    set(gca, "GridAlpha", 0.3, "FontName", "Times New Roman")
    xlim([0, t_elev(end)])
    ylim([0.5, 7.5])
    yticks(1:7)

    xlabel("Tid [s]", 'FontName', 'Times New Roman')
    ylabel("Etasje", 'FontName', 'Times New Roman')
    legend(h, "Elevator", "Request up", "Request down", "Cabin request", ...
           "Location", "best", 'FontName', 'Times New Roman')
    fontsize(30, "points")
end
