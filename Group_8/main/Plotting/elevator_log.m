% ======================== HOW TO USE ===============================
% MODE = "log":     Record one run from the Arduino, save it as
%                   scenario<SCENARIO>.xlsx (e.g. scenario1.xlsx) and plot it.
%                     1. Upload the Arduino code and CLOSE the Serial Monitor.
%                     2. Put the cabin at floor 1 (the Arduino restarts when
%                        MATLAB connects).
%                     3. Set SCENARIO, press Run, then press the floor buttons.
% MODE = "plot":    Plot a saved scenario<SCENARIO>.xlsx again (no Arduino,
%                   nothing is recorded or overwritten).
% MODE = "compare": Saved scenario 1 and 2 beside each other.
%                   Log both first: SCENARIO = 1, Run; SCENARIO = 2, Run.
% MODE = "door":    Saved scenario SCENARIO with the door position underneath.
% In the plots: line = direction (black stopped, green up, red down),
% block at a floor = door (dark: opening/closing, light: fully open).
% DEMO = true:      Use example data instead of the Arduino / saved files.
% SAVE_AS = "name.eps" (or .pdf): saves the figure in its real size.
%                   Do NOT use saveas() or File > Save As: they ignore the size.
%                   In Overleaf, include it WITHOUT width=...:
%                   \includegraphics{name.eps}
% The figure is made in its real size (cm), so the text in the figure gets
% the same size as the report text. Set TEXT_WIDTH and FONT_PT in
% plot_settings() at the bottom to match your report.
% ===================================================================

clear; clc; close all;

% Work in the folder this file is in, so scenario*.xlsx and the saved
% figures are always found/saved next to elevator_log.m.
cd(fileparts(mfilename("fullpath")));

%---------------------- Settings ---------------------------
MODE     = "door";    % "log", "plot", "compare" or "door"
SCENARIO = 3;        % Scenario to log ("log") or to plot ("plot", "door")
DEMO     = false;    % true = example data, no Arduino or files needed
PORT     = "COM4";   % Arduino IDE: Tools > Port (close Serial Monitor first)
DURATION = 12;       % Logging time [s]
SAVE_AS  = "elevator_door_safety.eps";       % e.g. "scenarios.eps" or "scenarios.pdf"; "" = don't save

%---------------------- Run ---------------------------------
switch MODE
    case "log"
        if DEMO
            d = load_scenario(SCENARIO, true);
        else
            T = read_arduino(PORT, DURATION);
            writetable(T, "scenario" + SCENARIO + ".xlsx");  % Close it in Excel first
            d = parse_log(T);
        end
        plot_single(d);

    case "plot"
        plot_single(load_scenario(SCENARIO, DEMO));

    case "compare"
        plot_compare(load_scenario(1, DEMO), load_scenario(2, DEMO));

    case "door"
        plot_with_door(load_scenario(SCENARIO, DEMO));
end

% Save in the real size (exportgraphics keeps the cm size and font size)
if SAVE_AS ~= ""
    exportgraphics(gcf, SAVE_AS, "ContentType", "vector");
end


%====================== Plot settings ======================

function S = plot_settings()
% All sizes and styles in one place.
% Sizes are [width, height] in cm = the real size in the report.
    TEXT_WIDTH = 16.5;  % Report text width [cm], from usepackages.tex:
                        % \setlength{\textwidth}{165mm}
    FONT_PT    = 11;    % Report font size [pt], from \documentclass[11pt]{report}

    S.single_size  = [TEXT_WIDTH, 5];  % "log"/"plot": one plot
    S.compare_size = [TEXT_WIDTH, 7];  % "compare":    two plots beside each other
    S.door_size    = [TEXT_WIDTH, 8];  % "door":       elevator on top, door below
    S.font         = FONT_PT;          % Text size in all figures [pt]
    S.elev_rows    = 2;           % "door": elevator plot height, in rows
    S.door_rows    = 1;           % "door": door plot height, in rows
                                  % (2 and 1 = elevator 2/3, door 1/3)
    S.line   = 1.5;               % Line thickness [pt]
    S.marker = 6;                 % Size of the request dots [pt] (also in the legend)
    S.green  = [0 0.6 0];         % Moving up / request up
    S.red    = [0.85 0.1 0.1];    % Moving down / request down
    S.blue   = [0.2941 0.6118 0.8275];  % Cabin request
    S.door_moving = [0.55 0.13 0.45];   % Door opening/closing (dark plum)
    S.door_open   = [0.93 0.76 0.91];   % Door fully open (light lilac pink)
    S.block  = 0.32;              % Door block half-height [floors]
    S.v_min  = 0.05;              % Speed [floors/s] counted as moving
end


%====================== Plots ==============================

function plot_single(d)
% One elevator plot with door blocks and requests.
    S = plot_settings();
    f = new_figure(S.single_size);
    ax = axes(f);
    h = draw_elevator(ax, d, S);
    xlabel(ax, "Time [s]")
    lg = add_legend(h, ax);
    lg.Location = "eastoutside";
    fontsize(f, S.font, "points")
end


function plot_compare(d1, d2)
% Scenario 1 and 2 beside each other (1 row, 2 columns), shared legend.
    S = plot_settings();
    f = new_figure(S.compare_size);
    tl = tiledlayout(f, 1, 2, "TileSpacing", "compact");  % 1 row x 2 columns

    ax1 = nexttile(tl);
    h = draw_elevator(ax1, d1, S);
    title(ax1, "Scenario 1")
    xlabel(ax1, "Time [s]")

    ax2 = nexttile(tl);
    draw_elevator(ax2, d2, S);
    title(ax2, "Scenario 2")
    xlabel(ax2, "Time [s]")
    ylabel(ax2, "")                      % Floor label only on the left plot

    lg = add_legend(h, ax1);
    lg.Layout.Tile = "north";            % One legend above both plots
    lg.NumColumns  = 4;
    lg.ItemTokenSize = [12, 8];          % Shorter line samples so the legend fits
    fontsize(f, S.font, "points")
end


function plot_with_door(d)
% Elevator on top, door position below, same time axis.
    S = plot_settings();
    f = new_figure(S.door_size);
    tl = tiledlayout(f, S.elev_rows + S.door_rows, 1, "TileSpacing", "compact");

    ax1 = nexttile(tl, [S.elev_rows 1]);
    h = draw_elevator(ax1, d, S);
    set(ax1, "XTickLabel", [])           % Time numbers only on the bottom plot
    lg = add_legend(h, ax1);
    lg.Layout.Tile = "east";             % Right of both plots, keeps them aligned

    ax2 = nexttile(tl, [S.door_rows 1]);
    % Same colours as the door blocks above: plum = opening/closing,
    % light lilac = fully open and still, black line = door standing still
    p = d.door_pct(:);  t = d.t_door(:);
    still = [diff(p) == 0; true] & [true; diff(p) == 0];
    area(ax2, t, p .* (still & p > 0), "FaceColor", S.door_open,   "EdgeColor", "none")
    hold(ax2, "on")
    area(ax2, t, p .* ~still,          "FaceColor", S.door_moving, "EdgeColor", "none")
    y_moving = p;  y_moving(still) = NaN;
    plot(ax2, t, p, "Color", [0 0 0], "LineWidth", S.line)
    plot(ax2, t, y_moving, "Color", S.door_moving, "LineWidth", S.line)
    grid(ax2, "on")
    set(ax2, "GridAlpha", 0.3, "FontName", "Times New Roman")
    ylim(ax2, [-10, 110])
    yticks(ax2, [0 100])
    yticklabels(ax2, ["Closed", "Open"])  % Instead of 0 % and 100 %
    ylabel(ax2, "Door")
    xlabel(ax2, "Time [s]")

    % Dashed lines where the door starts opening and where it is fully closed again
    edges = t(~still & ([true; still(1:end-1)] | [still(2:end); true]) & p == 0);
    for ax = [ax1, ax2]
        xline(ax, edges, "--", "Color", [0.3 0.3 0.3], "LineWidth", 1, ...
              "HandleVisibility", "off")   % Not in the legend
    end

    linkaxes([ax1, ax2], "x")            % Zooming one zooms both
    xlim(ax1, [0, d.t_elev(end)])
    fontsize(f, S.font, "points")
end


%====================== Plot helpers =======================

function f = new_figure(size)
    % Undocked and not resizable: a docked or resized window changes the
    % figure size, and then the text in the report gets too small.
    f = figure("Units", "centimeters", "WindowStyle", "normal", "Resize", "off");
    f.Position = [2, 2, size];           % [x, y, width, height] in cm
    theme(f, "light")                    % White background, also in dark mode
end


function h = draw_elevator(ax, d, S)
% Door blocks at the floor, elevator line coloured by direction, requests on top.
    hold(ax, "on")
    t = d.t_elev;
    y = d.pos_elev;

    % 1) Door blocks (drawn first so everything else lies on top)
    door = interp1(d.t_door, d.door_pct, t, "nearest", 0);
    state = zeros(size(t));
    state(door > 1)   = 1;               % Door opening/closing
    state(door >= 99) = 2;               % Door fully open
    colors = {S.door_moving, S.door_open};
    for c = 1:2
        edges = diff([0, state == c, 0]);
        starts = find(edges == 1);
        stops  = find(edges == -1);      % First sample after the block
        for i = 1:numel(starts)
            x0 = t(starts(i));
            x1 = t(min(stops(i), numel(t)));
            fl = round(y(starts(i)));    % Floor the door opens at
            rectangle(ax, "Position", [x0, fl - S.block, x1 - x0, 2 * S.block], ...
                      "FaceColor", colors{c}, "EdgeColor", "none");
        end
    end

    % 2) Elevator line: black = stopped, green = up, red = down
    v = gradient(y, t);                  % Speed [floors/s]
    dir = zeros(size(t));
    dir(v >  S.v_min) = 1;
    dir(v < -S.v_min) = -1;
    line_colors = {[0 0 0], S.green, S.red};
    dir_values  = [0, 1, -1];
    for k = 1:3
        m = dir == dir_values(k);
        m = m | [m(2:end), false];       % Join the pieces without gaps
        y_part = y;
        y_part(~m) = NaN;
        plot(ax, t, y_part, "Color", line_colors{k}, "LineWidth", S.line)
        h(k) = plot(ax, NaN, NaN, "Color", line_colors{k}, "LineWidth", S.line);  % Legend
    end

    % Legend squares for the door blocks
    h(4) = plot(ax, NaN, NaN, "s", "MarkerSize", S.marker + 4, ...
                "MarkerFaceColor", S.door_moving, "MarkerEdgeColor", "none");
    h(5) = plot(ax, NaN, NaN, "s", "MarkerSize", S.marker + 4, ...
                "MarkerFaceColor", S.door_open, "MarkerEdgeColor", "none");

    % 3) Requests: rings for hall calls, filled dot for cabin calls.
    %    plot() markers keep the same size in the legend.
    sel = @(type) d.requests(d.requests.type == type, :);
    up = sel("up"); down = sel("down"); cab = sel("cabin");
    h(6) = plot(ax, [up.t; NaN], [up.floor; NaN], "o", "MarkerSize", S.marker, ...
                "LineWidth", S.line, "MarkerEdgeColor", S.green, "MarkerFaceColor", "w");
    h(7) = plot(ax, [down.t; NaN], [down.floor; NaN], "o", "MarkerSize", S.marker, ...
                "LineWidth", S.line, "MarkerEdgeColor", S.red, "MarkerFaceColor", "w");
    h(8) = plot(ax, [cab.t; NaN], [cab.floor; NaN], "o", "MarkerSize", S.marker, ...
                "MarkerEdgeColor", S.blue, "MarkerFaceColor", S.blue);

    grid(ax, "on")
    set(ax, "GridAlpha", 0.3, "FontName", "Times New Roman", "Layer", "bottom")
    xlim(ax, [0, t(end)])
    ylim(ax, [0.5, 7.5])
    yticks(ax, 1:7)
    ylabel(ax, "Floor")
end


function lg = add_legend(h, ax)
    lg = legend(ax, h, "Stopped", "Moving up", "Moving down", ...
                "Door moving", "Door open", ...
                "Request up", "Request down", "Cabin request", ...
                "Location", "best", "FontName", "Times New Roman");
end


%====================== Data ===============================

function T = read_arduino(port, duration)
% Reads "t_ms,kind,value" lines from Plotting.ino for DURATION seconds.
% kind: P = encoder count, O = door position (both 50 Hz), F = reached floor,
%       U = hall call up, D = hall call down, C = cabin request.
    s = serialport(port, 115200);        % Opening the port resets the Arduino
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

    T = table(t', kind', val', 'VariableNames', ["t_s", "kind", "value"]);
end


function d = load_scenario(n, demo)
% Loads scenario n from scenario<n>.xlsx, or example data if demo.
    if demo
        d = example_data(n);
    else
        d = parse_log(readtable("scenario" + n + ".xlsx"));
    end
end


function d = parse_log(T)
% Turns the raw log into elevator position, door position and requests.
    COUNTS_PER_FLOOR = 8384;             % Same as in the Arduino code
    DOOR_HALF_STEPS  = 200;              % Same as in the Arduino code

    t = T.t_s'; kind = string(T.kind)'; val = T.value';

    isP = kind == "P";                   % Elevator, in floors (1 = floor 1)
    d.t_elev   = t(isP);
    d.pos_elev = val(isP) / COUNTS_PER_FLOOR + 1;

    isO = kind == "O";                   % Door, 0 = closed, 100 = open
    d.t_door   = t(isO);
    d.door_pct = val(isO) / DOOR_HALF_STEPS * 100;

    names = dictionary(["U", "D", "C"], ["up", "down", "cabin"]);
    r = ismember(kind, ["U", "D", "C"]);
    d.requests = table(t(r)', val(r)', names(kind(r))', ...
                       'VariableNames', ["t", "floor", "type"]);
end


function d = example_data(n)
% Example runs with smooth ramps (used when DEMO = true).
    if n == 2
        % Cabin call to 7, down call at 3, cabin call to 1
        key_t   = [0 2 7 11.5 15 19.5 24 28];
        key_pos = [1 1 7 7    3  3    1  1 ];
        door_t   = [0 7.1 7.7 10.8 11.4 15.1 15.7 18.8 19.4 24.1 24.7 28];
        door_pct = [0 0   100 100  0    0    100  100  0    0    100  100];
        req = table([1.0; 5.0; 16.0], [7; 3; 1], ["cabin"; "down"; "cabin"]);
    else
        % Cabin call to 4, up call at 2, down call at 6, cabin call to 1
        key_t   = [0 2.5 6 11 14 19 23.5 28 30 32];
        key_pos = [1 1   4 4  6  6  2    2  1  1 ];
        door_t   = [0 6.1 6.7 10.3 10.9 14.1 14.7 18.3 18.9 23.6 24.2 27.3 27.9 30.1 30.7 32];
        door_pct = [0 0   100 100  0    0    100  100  0    0    100  100  0    0    100  100];
        req = table([2.0; 6.0; 7.5; 23.0], [4; 2; 6; 1], ["cabin"; "up"; "down"; "cabin"]);
    end

    d.t_elev   = 0:0.02:key_t(end);
    d.pos_elev = interp1(key_t, key_pos, d.t_elev, "pchip");
    d.t_door   = d.t_elev;
    d.door_pct = interp1(door_t, door_pct, d.t_door, "pchip");
    req.Properties.VariableNames = ["t", "floor", "type"];
    d.requests = req;
end
